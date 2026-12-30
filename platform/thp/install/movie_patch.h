// An HD movie made from the disc's own movie and a patch (tools/media/movie_patch.py, SMP1): the patch has the
// pictures, the disc's movie the sound and the timing.
#ifndef PORT_MOVIE_PATCH_H
#define PORT_MOVIE_PATCH_H

#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <string>

namespace hd_movies {

// Writes the HD movie to `output`. False with `error` set when either file is not what it should be, the drive
// refuses, or `stopped` says so; `output` may be left half written then. The caller checks its checksum.
bool applyPatch(std::span<const std::uint8_t> original, const std::filesystem::path& patch,
                const std::filesystem::path& output, const std::function<bool()>& stopped, std::string& error);

} // namespace hd_movies

#endif
