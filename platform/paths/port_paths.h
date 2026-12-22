// Where the port's files are: the player's data, caches, and what ships beside the program.
#ifndef PORT_PATHS_H
#define PORT_PATHS_H

#include <string>
#include <vector>

namespace port_paths {

// Saves, settings, mods and their data: RECOMPLAUNCHER_DATA, else the system's per-user folder. Not made here.
std::string data();

// What can be made again (shaders, texture indexes), made when missing; empty where there is no home folder.
std::string cache();

// The running program, and the folder it is in; empty when the system does not say.
std::string programPath();
std::string programDir();

// A file the player edits (settings.txt, bindings.txt): the working directory's or the checkout's when there is
// one, else the data folder's, whether or not it exists yet. In a package always the data folder's.
std::string playerFile(const char* name);

// Prefixes ("" or ending in '/') to look for mods/ and assets/ under, in order.
std::vector<std::string> assetRoots();

// Makes a folder and those above it.
void makeDirs(const std::string& path);

} // namespace port_paths

#endif
