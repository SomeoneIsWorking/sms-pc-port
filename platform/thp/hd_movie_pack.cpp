// Which HD movie pack plays: the one the game installed (platform/thp/install), one found under mods/, or one
// SMS_HD_CUTSCENES names.
#include <sms_hd_movies.h>
#include "port_paths.h"
#include <cstdlib>
#include <string>
#include <sys/stat.h>

extern "C" int GXPC_TexturePacksOn(void) __attribute__((weak));

namespace {

const char* const kMovies[] = {
    "autodemoA", "bath", "demogeso", "Entrance", "epilogue", "EX128x144_q0",
    "kagemario", "KuppaJr", "MechaKuppa", "NozuruA", "NozuruB", "omakeA",
    "omakeB", "openingA", "openingBA", "openingBB", "openingBC", "Pakkun",
    "staffroll", "stolennozuru", "stolenpeach"
};

bool regular_file(const std::string& path)
{
    struct stat st;
    return stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

bool complete_pack(const std::string& directory)
{
    if (!regular_file(directory + "/sms-hd-cutscenes-v1.complete"))
        return false;
    for (const char* movie : kMovies)
        if (!regular_file(directory + "/files/data/" + movie + ".thp"))
            return false;
    return true;
}

// Unset: a pack found plays with HD textures.
enum Choice { kUnset, kOff, kOn, kFolder };

struct Selection {
    Selection() : choice(kUnset), install(port_paths::data() + "/mods/hd-cutscenes")
    {
        const char* set = std::getenv("SMS_HD_CUTSCENES");
        const std::string value(set ? set : "");
        if (value == "0")
            choice = kOff;
        else if (value == "1")
            choice = kOn;
        else if (!value.empty()) {
            choice = kFolder;
            folder = value;
        }
    }

    // The pack's folder, or empty.
    std::string find() const
    {
        if (choice == kOff || (choice == kUnset && GXPC_TexturePacksOn && !GXPC_TexturePacksOn()))
            return std::string();
        if (choice == kFolder)
            return complete_pack(folder) ? folder : std::string();
        if (complete_pack(install))
            return install;
        for (const std::string& root : port_paths::assetRoots())
            if (complete_pack(root + "mods/hd-cutscenes"))
                return root + "mods/hd-cutscenes";
        return std::string();
    }

    Choice choice;
    std::string folder;  // SMS_HD_CUTSCENES's
    std::string install;
    std::string playing; // what port_hd_cutscene_directory last gave
};

// Made at the first question, when settings.txt has been read.
Selection& selection()
{
    static Selection* made = new Selection;
    return *made;
}

} // namespace

extern "C" const char* port_hd_cutscene_directory(void)
{
    Selection& s = selection();
    s.playing    = s.find();
    return s.playing.empty() ? nullptr : s.playing.c_str();
}

extern "C" void port_hd_movies_play(int on) { selection().choice = on ? kOn : kOff; }
extern "C" int port_hd_movies_wanted(void) { return selection().choice == kOn; }
extern "C" int port_hd_movies_folder_named(void) { return selection().choice == kFolder; }
extern "C" const char* port_hd_movies_install_folder(void) { return selection().install.c_str(); }

extern "C" const char* port_hd_movie_name(int index)
{
    return index >= 0 && index < int(sizeof kMovies / sizeof *kMovies) ? kMovies[index] : nullptr;
}
