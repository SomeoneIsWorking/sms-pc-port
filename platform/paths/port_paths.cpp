#include "port_paths.h"

#include <cstdint>
#include <cstdlib>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#else
#include <unistd.h>
#endif
#ifdef __APPLE__
#include <climits>
#include <mach-o/dyld.h>
#endif

namespace port_paths {
namespace {

const char kFolder[] = "/sms-port";

const char* variable(const char* name)
{
	const char* value = getenv(name);
	return value && *value ? value : nullptr;
}

bool isFile(const std::string& path)
{
	struct stat st;
	return stat(path.c_str(), &st) == 0 && (st.st_mode & S_IFMT) == S_IFREG;
}

// Whether the working directory's files count: not in a package (tools/release puts its defaults beside the
// program) or under RecompLauncher.
bool inCheckout()
{
	return !variable("RECOMPLAUNCHER_DATA") && !isFile(programDir() + "/default-settings.txt");
}

} // namespace

std::string data()
{
	if (const char* launcher = variable("RECOMPLAUNCHER_DATA"))
		return launcher;
	if (const char* xdg = variable("XDG_DATA_HOME"))
		return std::string(xdg) + kFolder;
#ifdef _WIN32
	if (const char* roaming = variable("APPDATA"))
		return std::string(roaming) + kFolder;
#endif
	const char* home = variable("HOME");
	return std::string(home ? home : ".") + "/.local/share" + kFolder;
}

std::string cache()
{
	std::string dir;
	if (const char* launcher = variable("RECOMPLAUNCHER_DATA"))
		dir = std::string(launcher) + "/cache";
#if defined(_WIN32)
	else if (const char* local = variable("LOCALAPPDATA"))
		dir = std::string(local) + kFolder;
#elif defined(__APPLE__)
	else if (const char* home = variable("HOME"))
		dir = std::string(home) + "/Library/Caches" + kFolder;
#else
	else if (const char* xdg = variable("XDG_CACHE_HOME"))
		dir = std::string(xdg) + kFolder;
	else if (const char* home = variable("HOME"))
		dir = std::string(home) + "/.cache" + kFolder;
#endif
	if (!dir.empty())
		makeDirs(dir);
	return dir;
}

std::string programPath()
{
	char path[4096];
#if defined(_WIN32)
	const DWORD size = GetModuleFileNameA(nullptr, path, sizeof path);
	return size && size < sizeof path ? std::string(path, size) : std::string();
#elif defined(__APPLE__)
	uint32_t size = sizeof path;
	char resolved[PATH_MAX];
	return _NSGetExecutablePath(path, &size) == 0 && realpath(path, resolved) ? std::string(resolved) : std::string();
#else
	// run.sh names the game where a private 32-bit loader is what /proc/self/exe shows
	if (const char* launched = variable("SMS_GAME_EXECUTABLE"))
		return launched;
	const ssize_t size = readlink("/proc/self/exe", path, sizeof path);
	return size > 0 && size < (ssize_t)sizeof path ? std::string(path, size) : std::string();
#endif
}

std::string programDir()
{
	const std::string path = programPath();
	const size_t slash     = path.find_last_of("/\\");
	return slash == std::string::npos ? std::string() : path.substr(0, slash);
}

std::string playerFile(const char* name)
{
	if (inCheckout())
		for (const char* root : { "", "../../" }) // the second from build/<os>-<arch>/
			if (isFile(std::string(root) + name))
				return std::string(root) + name;
	return data() + "/" + name;
}

std::vector<std::string> assetRoots()
{
	std::vector<std::string> roots;
	if (inCheckout()) {
		roots.push_back("");
		roots.push_back("../../"); // from build/<os>-<arch>/
	}
	roots.push_back(data() + "/");
	const std::string program = programDir();
	if (!program.empty())
		roots.push_back(program + "/");
	return roots;
}

void makeDirs(const std::string& path)
{
	for (size_t i = 1; i <= path.size(); i++)
		if (i == path.size() || path[i] == '/' || path[i] == '\\') {
			const std::string part = path.substr(0, i);
#ifdef _WIN32
			_mkdir(part.c_str());
#else
			mkdir(part.c_str(), 0755);
#endif
		}
}

} // namespace port_paths
