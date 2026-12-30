// Installs the HD movies: each patch is downloaded, put together with the disc's own movie and checked, while the
// game goes on. A movie that is done stays done, so a stopped or failed install goes on from there.
#ifndef PORT_MOVIE_INSTALLER_H
#define PORT_MOVIE_INSTALLER_H

#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <lucent/worker.h>

namespace hd_movies {

struct Movie {
    std::string discPath; // "data/bath.thp"
    std::string url;
    std::string sourceSha256;
    std::string targetSha256;
    std::string patchSha256;
    std::uint64_t targetBytes = 0;
    std::uint64_t patchBytes = 0;
};

// tools/media/cutscene-release.json.
struct Catalog {
    std::string text;
    std::string release;
    std::vector<Movie> movies;

    static std::optional<Catalog> read(std::string text);
    std::uint64_t patchBytes() const;
};

// A file of the disc as it was pressed; empty when it is not there.
using DiscFile = std::function<std::vector<std::uint8_t>(const std::string& path)>;

class Installer {
public:
    struct State {
        bool running = false;
        std::uint64_t done = 0;  // bytes of the downloads finished, of Catalog::patchBytes()
        std::string failure;     // why the last run ended early, as the menu shows it; empty when stopped
    };

    Installer(Catalog catalog, std::filesystem::path folder, DiscFile disc);

    // The bytes the drive must have free to go on, and whether it has them.
    std::uint64_t bytesNeeded() const;
    bool fits() const;

    void start();
    void stop(); // asks; state() tells when the work has ended
    State state() const;
    const Catalog& catalog() const {
        return catalog_;
    }

private:
    void run(const lucent::StopToken& token);
    // Empty when the movie is in place.
    std::string install(const Movie& movie, std::uint64_t before, const lucent::StopToken& token);
    std::string download(const Movie& movie, const std::filesystem::path& to, std::uint64_t before,
                         const lucent::StopToken& token);
    std::filesystem::path target(const Movie& movie) const;
    bool finished(const Movie& movie) const;
    void progress(std::uint64_t done);

    Catalog catalog_;
    std::filesystem::path folder_;
    DiscFile disc_;
    mutable std::mutex mutex_;
    State state_;
    lucent::Worker worker_; // last: it ends before what it uses
};

} // namespace hd_movies

#endif
