#include "disc_choice_window.h"

#include "port_paths.h"
#include "port_platform.h"
#include "port_settings.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#else
#include <spawn.h>
#include <sys/wait.h>
extern char** environ;
#endif

namespace {

bool isOn(const char* variable)
{
	const char* value = getenv(variable);
	return value && *value && strcmp(value, "0") != 0;
}

// Runs a program to its end; its exit status, or -1.
int run(const std::vector<std::string>& command)
{
#ifdef _WIN32
	std::string line;
	for (const std::string& part : command)
		line += (line.empty() ? "\"" : " \"") + part + "\"";
	STARTUPINFOA start = {};
	start.cb           = sizeof start;
	PROCESS_INFORMATION process;
	if (!CreateProcessA(command[0].c_str(), &line[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &start, &process))
		return -1;
	DWORD status = 0;
	WaitForSingleObject(process.hProcess, INFINITE);
	const bool known = GetExitCodeProcess(process.hProcess, &status) != 0;
	CloseHandle(process.hThread);
	CloseHandle(process.hProcess);
	return known ? (int)status : -1;
#else
	std::vector<char*> arguments;
	for (const std::string& part : command)
		arguments.push_back(const_cast<char*>(part.c_str()));
	arguments.push_back(nullptr);
	pid_t child;
	if (posix_spawn(&child, arguments[0], nullptr, nullptr, arguments.data(), environ) != 0)
		return -1;
	int status = 0;
	return waitpid(child, &status, 0) == child && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
#endif
}

std::string readLine(const std::string& path)
{
	std::string line;
	if (FILE* f = fopen(path.c_str(), "rb")) {
		char buffer[4096];
		line.assign(buffer, fread(buffer, 1, sizeof buffer, f));
		fclose(f);
	}
	return line;
}

} // namespace

std::string port_choose_disc(const std::string& reason)
{
	if (isOn("SMS_HEADLESS") || isOn("SMS_HIDDEN_WINDOW"))
		return std::string();
#ifdef _WIN32
	const std::string program = port_paths::programDir() + "/sms-setup.exe";
#else
	const std::string program = port_paths::programDir() + "/sms-setup";
#endif
	struct stat st;
	if (stat(program.c_str(), &st) != 0)
		return std::string();
	const std::string folder = port_paths::data();
	const std::string result = folder + "/disc-choice.txt";
	port_paths::makeDirs(folder);
	std::vector<std::string> command = { program, "--result", result };
	if (!reason.empty()) {
		command.push_back("--reason");
		command.push_back(reason);
	}
	const int status       = run(command);
	const std::string disc = status == 0 ? readLine(result) : std::string();
	remove(result.c_str());
	port_log("[dvd] the disc window ended with %d%s\n", status, disc.empty() ? "" : "; a disc image was chosen");
	if (!disc.empty())
		port_settings_save_line("SMS_DISC_IMAGE", disc.c_str());
	return disc;
}
