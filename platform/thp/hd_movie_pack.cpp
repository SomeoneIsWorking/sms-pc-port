#include <sms_hd_movies.h>
#include "port_paths.h"
#include <cstdlib>
#include <string>
#include <sys/stat.h>

namespace {
bool regular_file(const std::string& path)
{
    struct stat st;
    return stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

bool complete_pack(const std::string& directory)
{
    if (!regular_file(directory + "/sms-hd-cutscenes-v1.complete"))
        return false;
    static const char* movies[] = {
        "autodemoA", "bath", "demogeso", "Entrance", "epilogue", "EX128x144_q0",
        "kagemario", "KuppaJr", "MechaKuppa", "NozuruA", "NozuruB", "omakeA",
        "omakeB", "openingA", "openingBA", "openingBB", "openingBC", "Pakkun",
        "staffroll", "stolennozuru", "stolenpeach"
    };
    for (const char* movie : movies)
        if (!regular_file(directory + "/files/data/" + movie + ".thp"))
            return false;
    return true;
}
}

// A pack named in SMS_HD_CUTSCENES plays whether or not HD textures are on, so
// the launcher can offer HD cutscenes without HD textures. Only the pack found
// in mods/ by itself follows HD Textures as it is set when a movie starts.
extern "C" int GXPC_TexturePacksOn(void) __attribute__((weak));
extern "C" const char* port_hd_cutscene_directory(void)
{
    const char* configured = std::getenv("SMS_HD_CUTSCENES");
    static std::string selected;
    selected.clear();
    if (configured && *configured) {
        if (std::string(configured) != "0" && complete_pack(configured))
            selected = configured;
    } else {
        if (GXPC_TexturePacksOn && !GXPC_TexturePacksOn())
            return nullptr;
        for (const std::string& root : port_paths::assetRoots())
            if (complete_pack(root + "mods/hd-cutscenes")) {
                selected = root + "mods/hd-cutscenes";
                break;
            }
    }
    return selected.empty() ? nullptr : selected.c_str();
}
