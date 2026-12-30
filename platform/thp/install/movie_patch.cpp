#include "movie_patch.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <numeric>
#include <optional>
#include <vector>

#include <lucent/json.h>

namespace hd_movies {
namespace {

// Offsets in a THP file's header.
constexpr std::size_t kLargestFrame = 0x08;
constexpr std::size_t kFrameCount = 0x14;
constexpr std::size_t kFirstFrameSize = 0x18;
constexpr std::size_t kFramesSize = 0x1c;
constexpr std::size_t kComponents = 0x20;
constexpr std::size_t kFirstFrame = 0x28;
constexpr std::size_t kLastFrame = 0x2c;
constexpr std::size_t kHeaderSize = 0x30;
constexpr std::size_t kComponentKinds = 4;
constexpr std::size_t kPictureSize = 20; // from the components, whose first is the picture
constexpr std::uint32_t kNewVersion = 0x11000;
constexpr std::uint32_t kMaxComponents = 16;
constexpr std::uint32_t kMaxFrames = 20000;
constexpr std::uint32_t kMaxPicture = 32U << 20U;
constexpr std::uint32_t kMaxPatchHeader = 65536;
constexpr std::size_t kFrameAlignment = 32;

using Bytes = std::span<const std::uint8_t>;

std::uint32_t read32(Bytes data, std::size_t at) {
    return std::uint32_t{data[at]} << 24U | std::uint32_t{data[at + 1]} << 16U | std::uint32_t{data[at + 2]} << 8U |
           std::uint32_t{data[at + 3]};
}

void write32(std::span<std::uint8_t> data, std::size_t at, std::uint32_t value) {
    data[at] = static_cast<std::uint8_t>(value >> 24U);
    data[at + 1] = static_cast<std::uint8_t>(value >> 16U);
    data[at + 2] = static_cast<std::uint8_t>(value >> 8U);
    data[at + 3] = static_cast<std::uint8_t>(value);
}

struct Movie {
    std::uint32_t frames = 0;
    std::size_t components = 0; // where they are described
    std::vector<std::uint8_t> kinds;
    std::uint32_t soundTracks = 1;
};

struct Frame {
    std::vector<std::uint32_t> sizes; // of each component, as the frame states them
    Bytes sound;                      // all that follows the picture
};

// A movie whose first component is its only picture, as all of the game's are.
std::optional<Movie> readMovie(Bytes data) {
    if (data.size() < kHeaderSize || data[0] != 'T' || data[1] != 'H' || data[2] != 'P' || data[3] != 0) {
        return std::nullopt;
    }
    Movie movie;
    movie.frames = read32(data, kFrameCount);
    movie.components = read32(data, kComponents);
    if (movie.frames == 0 || movie.frames > kMaxFrames || movie.components > data.size() - kHeaderSize) {
        return std::nullopt;
    }
    const std::uint32_t count = read32(data, movie.components);
    const bool tracksNamed = read32(data, 4) == kNewVersion;
    if (count == 0 || count > kMaxComponents) {
        return std::nullopt;
    }
    std::size_t at = movie.components + kPictureSize;
    for (std::uint32_t i = 0; i < count; i++) {
        const std::uint8_t kind = data[movie.components + kComponentKinds + i];
        const std::size_t size = kind == 0 ? (tracksNamed ? 12 : 8) : (tracksNamed ? 16 : 12);
        if ((kind == 0) != (i == 0) || kind > 1 || at + size > data.size()) {
            return std::nullopt;
        }
        if (kind == 1 && tracksNamed) {
            movie.soundTracks = read32(data, at + 12);
        }
        movie.kinds.push_back(kind);
        at += size;
    }
    return movie;
}

std::optional<std::vector<Frame>> readFrames(Bytes data, const Movie& movie) {
    std::vector<Frame> frames;
    frames.reserve(movie.frames);
    std::size_t at = read32(data, kFirstFrame);
    std::size_t size = read32(data, kFirstFrameSize);
    const std::size_t head = 8 + 4 * movie.kinds.size();
    for (std::uint32_t i = 0; i < movie.frames; i++) {
        if (size < head || at > data.size() || size > data.size() - at) {
            return std::nullopt;
        }
        Frame frame;
        std::uint64_t sound = 0;
        for (std::size_t c = 0; c < movie.kinds.size(); c++) {
            frame.sizes.push_back(read32(data, at + 8 + 4 * c));
            if (c > 0) {
                sound += std::uint64_t{frame.sizes.back()} * movie.soundTracks;
            }
        }
        if (head + frame.sizes[0] + sound > size) {
            return std::nullopt;
        }
        frame.sound = data.subspan(at + head + frame.sizes[0], static_cast<std::size_t>(sound));
        frames.push_back(std::move(frame));
        const std::uint32_t next = read32(data, at);
        at += size;
        size = next;
    }
    return frames;
}

class Patch {
public:
    explicit Patch(const std::filesystem::path& path) : file_{path, std::ios::binary} {
    }

    // The pictures' width, height and number.
    struct Header {
        std::uint32_t width = 0;
        std::uint32_t height = 0;
        std::uint32_t frames = 0;
    };

    std::optional<Header> header() {
        std::array<std::uint8_t, 8> start{};
        if (!read(start) || start[0] != 'S' || start[1] != 'M' || start[2] != 'P' || start[3] != '1') {
            return std::nullopt;
        }
        const std::uint32_t size = read32(start, 4);
        if (size == 0 || size > kMaxPatchHeader) {
            return std::nullopt;
        }
        std::vector<std::uint8_t> text(size);
        if (!read(text)) {
            return std::nullopt;
        }
        std::string error;
        const std::optional<lucent::json::Value> value =
            lucent::json::parse(std::string{text.begin(), text.end()}, error);
        if (!value) {
            return std::nullopt;
        }
        const auto number = [&value](const char* key) -> std::uint32_t {
            const lucent::json::Value* member = value->find(key);
            const std::optional<std::int64_t> read = member != nullptr ? member->integer() : std::nullopt;
            return read && *read > 0 && *read <= kMaxFrames ? static_cast<std::uint32_t>(*read) : 0;
        };
        return Header{number("width"), number("height"), number("frames")};
    }

    // The size of the picture that comes next, 0 when there is none that could be one.
    std::uint32_t nextSize() {
        std::array<std::uint8_t, 4> size{};
        if (!read(size)) {
            return 0;
        }
        const std::uint32_t value = read32(size, 0);
        return value <= kMaxPicture ? value : 0;
    }

    bool read(std::span<std::uint8_t> out) {
        file_.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size()));
        return file_.good();
    }
    bool skip(std::uint32_t size) {
        file_.seekg(size, std::ios::cur);
        return file_.good();
    }
    std::streamoff position() {
        return file_.tellg();
    }
    void go(std::streamoff to) {
        file_.clear();
        file_.seekg(to);
    }

private:
    std::ifstream file_;
};

} // namespace

bool applyPatch(std::span<const std::uint8_t> original, const std::filesystem::path& patch,
                const std::filesystem::path& output, const std::function<bool()>& stopped, std::string& error) {
    const std::optional<Movie> movie = readMovie(original);
    const std::optional<std::vector<Frame>> frames = movie ? readFrames(original, *movie) : std::nullopt;
    if (!frames) {
        error = "the disc's movie cannot be read";
        return false;
    }
    error = "the download is damaged";
    Patch pictures{patch};
    const std::optional<Patch::Header> header = pictures.header();
    if (!header || header->frames != movie->frames || header->width == 0 || header->height == 0) {
        return false;
    }
    const std::size_t head = 8 + 4 * movie->kinds.size();
    const std::streamoff first = pictures.position();
    // Each frame states the size of the next, so all sizes come before the first is written.
    std::vector<std::uint32_t> sizes;
    for (const Frame& frame : *frames) {
        const std::uint32_t picture = pictures.nextSize();
        if (picture == 0 || !pictures.skip(picture)) {
            return false;
        }
        const std::size_t size = head + picture + frame.sound.size() + kFrameAlignment - 1;
        sizes.push_back(static_cast<std::uint32_t>(size & ~(kFrameAlignment - 1)));
    }

    const std::size_t prefixSize = read32(original, kFirstFrame);
    if (prefixSize < movie->components + kPictureSize + 8 || prefixSize > original.size()) {
        error = "the disc's movie cannot be read";
        return false;
    }
    std::vector<std::uint8_t> bytes(original.begin(), original.begin() + static_cast<std::ptrdiff_t>(prefixSize));
    const auto total = static_cast<std::uint32_t>(std::accumulate(sizes.begin(), sizes.end(), std::uint64_t{0}));
    write32(bytes, movie->components + kPictureSize, header->width);
    write32(bytes, movie->components + kPictureSize + 4, header->height);
    write32(bytes, kLargestFrame, *std::max_element(sizes.begin(), sizes.end()));
    write32(bytes, kFirstFrameSize, sizes.front());
    write32(bytes, kFramesSize, total);
    write32(bytes, kLastFrame, static_cast<std::uint32_t>(prefixSize) + total - sizes.back());

    std::ofstream out{output, std::ios::binary | std::ios::trunc};
    const auto put = [&out](std::span<const std::uint8_t> data) {
        out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    };
    put(bytes);
    pictures.go(first);
    for (std::size_t i = 0; i < frames->size(); i++) {
        if (stopped && stopped()) {
            error.clear();
            return false;
        }
        const Frame& frame = (*frames)[i];
        const std::uint32_t picture = pictures.nextSize();
        bytes.assign(sizes[i], 0);
        write32(bytes, 0, sizes[(i + 1) % sizes.size()]);
        write32(bytes, 4, sizes[(i + sizes.size() - 1) % sizes.size()]);
        write32(bytes, 8, picture);
        for (std::size_t c = 1; c < frame.sizes.size(); c++) {
            write32(bytes, 8 + 4 * c, frame.sizes[c]);
        }
        if (!pictures.read(std::span{bytes}.subspan(head, picture))) {
            return false;
        }
        std::copy(frame.sound.begin(), frame.sound.end(), bytes.begin() + static_cast<std::ptrdiff_t>(head + picture));
        put(bytes);
    }
    out.close();
    if (!out) {
        error = "the drive cannot be written";
        return false;
    }
    error.clear();
    return true;
}

} // namespace hd_movies
