// Runs the HD movie installer once (test_movie_installer.py): <catalog> <folder of the disc's files> <install folder>.
// Prints why it ended early, and exits 1 then.
#include "movie_installer.h"

#include <cstdarg>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <thread>

extern "C" void port_log(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    std::vfprintf(stderr, fmt, args);
    va_end(args);
}

namespace {
std::vector<std::uint8_t> bytesOf(const std::filesystem::path& path) {
    std::ifstream file{path, std::ios::binary};
    return {std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 4) {
        return 2;
    }
    const std::vector<std::uint8_t> text = bytesOf(argv[1]);
    std::optional<hd_movies::Catalog> catalog = hd_movies::Catalog::read({text.begin(), text.end()});
    if (!catalog) {
        return 2;
    }
    const std::filesystem::path disc = argv[2];
    hd_movies::Installer installer{std::move(*catalog), argv[3], [&disc](const std::string& path) {
                                       return bytesOf(disc / path);
                                   }};
    if (!installer.fits()) {
        return 2;
    }
    installer.start();
    while (installer.state().running) {
        std::this_thread::sleep_for(std::chrono::milliseconds{2});
    }
    const hd_movies::Installer::State state = installer.state();
    std::puts(state.failure.c_str());
    return state.failure.empty() && state.done == installer.catalog().patchBytes() ? 0 : 1;
}
