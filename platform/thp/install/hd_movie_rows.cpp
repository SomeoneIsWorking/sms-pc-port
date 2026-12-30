// OPTIONS, Graphics, HD Movies: On plays the installed pack, or installs it while the game goes on.
#include "cutscene_catalog.h"
#include "movie_installer.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

#include <dolphin/dvd.h>

#include "port_platform.h"
#include "port_settings.h"
#include "sms_hd_movies.h"

namespace hd_movies {
namespace {

constexpr double kGigabyte = 1e9;
constexpr double kMegabyte = 1e6;

std::vector<std::uint8_t> pressed(const std::string& path) {
    std::size_t size = 0;
    const std::unique_ptr<void, decltype(&std::free)> file{port_dvd_read_pressed(path.c_str(), &size), &std::free};
    const auto* bytes = static_cast<const std::uint8_t*>(file.get());
    return file ? std::vector<std::uint8_t>{bytes, bytes + size} : std::vector<std::uint8_t>{};
}

std::unique_ptr<Installer> g_installer; // once the option was turned on without a pack
std::string g_value;                    // the texts the menu shows
std::string g_refusal;

bool running() {
    return g_installer && g_installer->state().running;
}

Installer* installer() {
    if (!g_installer) {
        std::optional<Catalog> catalog = Catalog::read(kCatalogText);
        if (!catalog) {
            port_log("[thp] the list of HD movies cannot be read\n");
            return nullptr;
        }
        g_installer = std::make_unique<Installer>(std::move(*catalog), port_hd_movies_install_folder(), pressed);
        std::atexit([] {
            g_installer.reset();
        });
    }
    return g_installer.get();
}

// The patches fit the North American disc's movies. A pack named in settings.txt or by the launcher is theirs.
int available() {
    const DVDDiskID* disc = DVDGetCurrentDiskID();
    return port_dvd_image() != nullptr && std::memcmp(disc->gameName, "GMSE", 4) == 0 &&
           std::memcmp(disc->company, "01", 2) == 0 && !port_hd_movies_folder_named() &&
           std::getenv("SMS_SETTINGS_SAVE") == nullptr;
}

int count() {
    return 2;
}

int get() {
    return port_hd_cutscene_directory() != nullptr || (port_hd_movies_wanted() && running());
}

const char* valueName(int value) {
    if (value == 1) {
        if (!running()) {
            return "On";
        }
        char text[32];
        const double done = static_cast<double>(g_installer->state().done);
        // The hint has the whole size: both do not fit between the arrows.
        if (done < kGigabyte) {
            std::snprintf(text, sizeof text, "%.0f MB", done / kMegabyte);
        } else {
            std::snprintf(text, sizeof text, "%.2f GB", done / kGigabyte);
        }
        g_value = text;
        return g_value.c_str();
    }
    g_value = g_installer ? g_installer->state().failure : std::string{};
    return port_hd_movies_wanted() && !g_value.empty() ? g_value.c_str() : "Off";
}

bool install() {
    Installer* const work = installer();
    if (work == nullptr) {
        g_refusal = "Not possible in this version";
        return false;
    }
    if (!work->fits()) {
        char text[64];
        std::snprintf(text, sizeof text, "%.1f GB must be free on the drive",
                      static_cast<double>(work->bytesNeeded()) / kGigabyte);
        g_refusal = text;
        return false;
    }
    work->start();
    return true;
}

int set(int value) {
    const bool was = port_hd_movies_wanted() != 0;
    port_hd_movies_play(value);
    if (value == 0) {
        if (g_installer) {
            g_installer->stop();
        }
        return 1;
    }
    if (port_hd_cutscene_directory() == nullptr && !install()) {
        port_hd_movies_play(was);
        return 0;
    }
    return 1;
}

const char* refusal() {
    return g_refusal.c_str();
}

const PortSetting kSettings[] = {
    {"hdMovies", PORT_SETTINGS_PAGE_GRAPHICS, 101, "HD Movies",
     "The cutscenes in high definition. On installs them first, a 5.7 GB download.", available, count, valueName, get,
     set, nullptr, refusal},
};

} // namespace
} // namespace hd_movies

extern "C" const PortSetting* port_movie_settings(int* count) {
    *count = 1;
    return hd_movies::kSettings;
}

extern "C" void port_hd_movies_resume(void) {
    if (hd_movies::available() && port_hd_movies_wanted() && port_hd_cutscene_directory() == nullptr &&
        !hd_movies::install()) {
        port_log("[thp] HD movies: %s\n", hd_movies::refusal());
    }
}
