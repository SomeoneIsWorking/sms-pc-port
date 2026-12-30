#include "movie_installer.h"

#include "movie_patch.h"

#include <algorithm>
#include <fstream>
#include <span>
#include <system_error>
#include <utility>

#include <lucent/content.h>
#include <lucent/json.h>
#include <self_update/transport.h>

extern "C" void port_log(const char* fmt, ...);

namespace hd_movies {
namespace {

namespace fs = std::filesystem;

constexpr const char* kMarker = "sms-hd-cutscenes-v1.complete";
constexpr const char* kRecord = "installed.json";
constexpr std::uint64_t kSpare = 64U << 20U;

// Shown as the option's value, so short.
constexpr const char* kDownloadFailed = "No download";
constexpr const char* kDriveFailed = "Drive full";
constexpr const char* kOtherDisc = "Other disc";
constexpr const char* kStopped = "stopped";

std::string textOf(const lucent::json::Value& object, const char* key) {
    const lucent::json::Value* member = object.find(key);
    const std::string* text = member != nullptr ? member->string() : nullptr;
    return text != nullptr ? *text : std::string{};
}

std::uint64_t bytesOf(const lucent::json::Value& object, const char* key) {
    const lucent::json::Value* member = object.find(key);
    const std::optional<std::int64_t> bytes = member != nullptr ? member->integer() : std::nullopt;
    return bytes && *bytes > 0 ? static_cast<std::uint64_t>(*bytes) : 0;
}

bool hasSha256(const fs::path& path, const std::string& expected) {
    std::string error;
    const std::optional<lucent::content::Sha256> digest = lucent::content::sha256_file(path, error);
    return digest && lucent::content::sha256_hex(*digest) == expected;
}

bool writeText(const fs::path& path, const std::string& text) {
    std::ofstream out{path, std::ios::binary | std::ios::trunc};
    out << text;
    out.close();
    return static_cast<bool>(out);
}

// Removed when the scope ends, whatever became of the work.
class TemporaryFile {
public:
    explicit TemporaryFile(fs::path path) : path_{std::move(path)} {
    }
    ~TemporaryFile() {
        std::error_code ignored;
        fs::remove(path_, ignored);
    }
    TemporaryFile(const TemporaryFile&) = delete;
    TemporaryFile& operator=(const TemporaryFile&) = delete;
    const fs::path& path() const {
        return path_;
    }

private:
    fs::path path_;
};

} // namespace

std::optional<Catalog> Catalog::read(std::string text) {
    std::string error;
    const std::optional<lucent::json::Value> value = lucent::json::parse(text, error);
    const lucent::json::Value* list = value ? value->find("movies") : nullptr;
    const lucent::json::Array* movies = list != nullptr ? list->array() : nullptr;
    if (movies == nullptr || movies->empty()) {
        return std::nullopt;
    }
    Catalog catalog;
    catalog.release = textOf(*value, "release");
    for (const lucent::json::Value& entry : *movies) {
        Movie movie{.discPath = textOf(entry, "disc_path"),
                    .url = textOf(entry, "url"),
                    .sourceSha256 = textOf(entry, "source_sha256"),
                    .targetSha256 = textOf(entry, "target_sha256"),
                    .patchSha256 = textOf(entry, "patch_sha256"),
                    .targetBytes = bytesOf(entry, "target_bytes"),
                    .patchBytes = bytesOf(entry, "patch_bytes")};
        if (movie.discPath.empty() || movie.url.empty() || movie.targetBytes == 0 || movie.patchBytes == 0) {
            return std::nullopt;
        }
        catalog.movies.push_back(std::move(movie));
    }
    catalog.text = std::move(text);
    return catalog;
}

std::uint64_t Catalog::patchBytes() const {
    std::uint64_t bytes = 0;
    for (const Movie& movie : movies) {
        bytes += movie.patchBytes;
    }
    return bytes;
}

Installer::Installer(Catalog catalog, fs::path folder, DiscFile disc)
    : catalog_{std::move(catalog)}, folder_{std::move(folder)}, disc_{std::move(disc)} {
}

fs::path Installer::target(const Movie& movie) const {
    return folder_ / "files" / movie.discPath;
}

// A movie gets its name only after its checksum was right, so the size tells.
bool Installer::finished(const Movie& movie) const {
    std::error_code error;
    const std::uintmax_t size = fs::file_size(target(movie), error);
    return !error && size == movie.targetBytes;
}

std::uint64_t Installer::bytesNeeded() const {
    std::uint64_t movies = 0;
    std::uint64_t patch = 0;
    for (const Movie& movie : catalog_.movies) {
        if (!finished(movie)) {
            movies += movie.targetBytes;
            patch = std::max(patch, movie.patchBytes);
        }
    }
    return movies + patch + kSpare;
}

bool Installer::fits() const {
    std::error_code error;
    fs::create_directories(folder_, error);
    const fs::space_info space = fs::space(folder_, error);
    return !error && space.available >= bytesNeeded();
}

void Installer::start() {
    worker_ = lucent::Worker{};
    {
        const std::lock_guard lock{mutex_};
        state_ = State{.running = true, .done = 0, .failure = {}};
    }
    worker_ = lucent::Worker{[this](const lucent::StopToken& token) {
        run(token);
    }};
}

void Installer::stop() {
    worker_.request_stop();
}

Installer::State Installer::state() const {
    const std::lock_guard lock{mutex_};
    return state_;
}

void Installer::progress(std::uint64_t done) {
    const std::lock_guard lock{mutex_};
    state_.done = done;
}

void Installer::run(const lucent::StopToken& token) {
    port_log("[thp] installing the HD movies in %s\n", folder_.string().c_str());
    std::string failure;
    std::uint64_t done = 0;
    for (const Movie& movie : catalog_.movies) {
        failure = install(movie, done, token);
        if (!failure.empty()) {
            break;
        }
        done += movie.patchBytes;
        progress(done);
    }
    if (failure.empty() && (!writeText(folder_ / kRecord, catalog_.text) ||
                            !writeText(folder_ / kMarker, catalog_.release + "\n"))) {
        failure = kDriveFailed;
    }
    port_log("[thp] HD movies: %s\n", failure.empty() ? "installed" : failure.c_str());
    const std::lock_guard lock{mutex_};
    state_.running = false;
    state_.failure = failure == kStopped ? std::string{} : failure;
}

std::string Installer::install(const Movie& movie, std::uint64_t before, const lucent::StopToken& token) {
    if (finished(movie)) {
        return {};
    }
    const fs::path to = target(movie);
    std::error_code error;
    fs::create_directories(to.parent_path(), error);
    if (error) {
        return kDriveFailed;
    }
    const std::vector<std::uint8_t> original = disc_(movie.discPath);
    if (lucent::content::sha256_hex(lucent::content::sha256(std::as_bytes(std::span{original}))) !=
        movie.sourceSha256) {
        return kOtherDisc;
    }
    const fs::path patch = fs::path{to}.concat(".patch");
    if (std::string failure = download(movie, patch, before, token); !failure.empty()) {
        return failure;
    }
    const TemporaryFile made{fs::path{to}.concat(".part")};
    std::string reason;
    const auto stopped = [&token] {
        return token.stop_requested();
    };
    if (!applyPatch(original, patch, made.path(), stopped, reason)) {
        if (token.stop_requested()) {
            return kStopped;
        }
        port_log("[thp] %s: %s\n", movie.discPath.c_str(), reason.c_str());
        return kDriveFailed;
    }
    if (!hasSha256(made.path(), movie.targetSha256)) {
        port_log("[thp] %s: the HD movie is not what it should be\n", movie.discPath.c_str());
        return kDriveFailed;
    }
    fs::rename(made.path(), to, error);
    if (error) {
        return kDriveFailed;
    }
    fs::remove(patch, error);
    return {};
}

// What arrived of a patch stays on the drive, and the next try goes on from there.
std::string Installer::download(const Movie& movie, const fs::path& to, std::uint64_t before,
                                const lucent::StopToken& token) {
    std::error_code error;
    const std::uintmax_t there = fs::file_size(to, error);
    std::uint64_t received = error || there > movie.patchBytes ? 0 : there;
    progress(before + received);
    while (received < movie.patchBytes) {
        const std::uint64_t from = received;
        std::ofstream file{to, std::ios::binary | (from == 0 ? std::ios::trunc : std::ios::app)};
        const self_update::Request request{
            .url = movie.url,
            .body =
                [&](std::string_view part) {
                    if (part.size() > movie.patchBytes - received) {
                        return false;
                    }
                    file.write(part.data(), static_cast<std::streamsize>(part.size()));
                    received += part.size();
                    progress(before + received);
                    return static_cast<bool>(file);
                },
            .stopped =
                [&token] {
                    return token.stop_requested();
                },
            .from = from};
        const self_update::Answer answer = self_update::get(request);
        file.close();
        if (token.stop_requested()) {
            return kStopped;
        }
        if (!file) {
            return kDriveFailed;
        }
        if (received == from) { // a line that breaks is tried again as long as each try brings something
            port_log("[thp] %s: HTTP %d, %llu of %llu bytes %s\n", movie.url.c_str(), answer.status,
                     static_cast<unsigned long long>(received), static_cast<unsigned long long>(movie.patchBytes),
                     answer.error.c_str());
            return kDownloadFailed;
        }
    }
    if (!hasSha256(to, movie.patchSha256)) {
        port_log("[thp] %s: the download is damaged\n", movie.url.c_str());
        fs::remove(to, error);
        return kDownloadFailed;
    }
    return {};
}

} // namespace hd_movies
