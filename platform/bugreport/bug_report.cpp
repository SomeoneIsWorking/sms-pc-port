// The in-game feedback (port_bug_report.h). Lucent's Draft owns the report's
// folder; this module fills it while the game is held at the top of its frame
// loop: the frame, the facts that place the moment, the settings, the log's
// tail and, in a level, a save state with the command that replays it. The form
// is the GX layer's (gx_bug_report_form.cpp).
#include "port_bug_report.h"
#include "port_platform.h"
#include "pad/pad.h"
#include "os/crash.h"

#include <lucent/bug_report.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

#ifdef _WIN32
#include <stdlib.h>
#define PORT_ENVIRON _environ
#else
#include <unistd.h>
#define PORT_ENVIRON environ
#endif

extern "C" {
const char* port_card_dir(void);
// The GX layer's form and frame; absent without a window library.
__attribute__((weak)) int GXPC_BugReportFormOpen(const char* where);
__attribute__((weak)) int GXPC_BugReportFormStep(void);
__attribute__((weak)) void GXPC_BugReportFormText(char* text, int cap);
__attribute__((weak)) void GXPC_BugReportFormDone(int ok, const char* message);
__attribute__((weak)) int GXPC_WriteFramePng(const char* path);
__attribute__((weak)) const char* GXPC_WindowTitle(void);
}

namespace port::bugreport {
namespace {

using lucent::bug_report::AttachmentRole;
using lucent::bug_report::Draft;

constexpr char kApplication[] = "sms-pc-port";
constexpr char kScreenFile[] = "screen.png";
constexpr char kStateFile[] = "state.smsstate";
constexpr char kSettingsFile[] = "settings.txt";
constexpr char kLogFile[] = "log.txt";
constexpr size_t kSummaryMax = 100;
constexpr int kLogTailBytes = 64 * 1024;
// A level busy with a disc read gets the next frames, as a save state does (half a second).
constexpr int kBusyFrames = 30;
// GXPC_BugReportFormStep's states (sms_gx/gx_pc.h).
constexpr int kFormSend = 1, kFormClosed = 2;

class Reports {
public:
    void request() { requested_ = true; }
    bool take() { return requested_.exchange(false); }
    void run(const PortBugReportPlace& place);

private:
    std::filesystem::path root();
    bool saveState(Draft& draft, const PortBugReportPlace& place);
    void attachCaptures(Draft& draft);
    void addFacts(Draft& draft, const PortBugReportPlace& place);
    void setReproduction(Draft& draft, const PortBugReportPlace& place);
    std::optional<std::filesystem::path> place(Draft& draft, std::string_view file);
    bool attach(Draft& draft, std::string_view file, AttachmentRole role, std::string_view label);
    void hold(Draft& draft, const std::string& where);

    std::atomic<bool> requested_{false};
    int busyFrames_ = 0;
    bool pruned_ = false;
};

Reports g_reports;

// The report's one-line summary from the player's text: its first line, the rest the description. A line too
// long for a title is cut at a word, with the whole text as the description.
void splitText(const std::string& typed, lucent::bug_report::PlayerText& out) {
    const size_t first = typed.find_first_not_of(" \n");
    if (first == std::string::npos) return;
    const std::string text = typed.substr(first, typed.find_last_not_of(" \n") + 1 - first);
    const size_t end = std::min(text.find('\n'), text.size());
    if (end <= kSummaryMax) {
        out.summary = text.substr(0, end);
        const size_t rest = text.find_first_not_of(" \n", end);
        out.description = rest == std::string::npos ? "" : text.substr(rest);
        return;
    }
    const size_t space = text.rfind(' ', kSummaryMax);
    out.summary = text.substr(0, space == std::string::npos || space == 0 ? kSummaryMax : space) + "...";
    out.description = text;
}

std::string whereText(const PortBugReportPlace& place) {
    if (!place.portable.stageName[0]) return "Not in a level";
    std::string where = place.portable.stageName;
    if (place.portable.episodeName[0]) where += std::string(" - ") + place.portable.episodeName;
    return where;
}

// '...' for a shell, the quotes inside closed and reopened.
std::string quoted(const std::string& text) {
    std::string out = "'";
    for (const char c : text) out += c == '\'' ? std::string("'\\''") : std::string(1, c);
    return out + "'";
}

// <data>/sms-port/bug-reports: beside the memory card's folder and the save states'.
std::filesystem::path Reports::root() {
    std::filesystem::path card(port_card_dir());
    if (!card.has_filename()) card = card.parent_path();  // a trailing slash
    return card.parent_path() / "bug-reports";
}

std::optional<std::filesystem::path> Reports::place(Draft& draft, std::string_view file) {
    std::string error;
    std::optional<std::filesystem::path> path = draft.path_for(file, error);
    if (!path) port_log("[bugreport] no place for %s: %s\n", std::string(file).c_str(), error.c_str());
    return path;
}

bool Reports::attach(Draft& draft, std::string_view file, AttachmentRole role, std::string_view label) {
    std::string error;
    if (draft.attach(file, role, label, error)) return true;
    port_log("[bugreport] could not attach %s: %s\n", std::string(file).c_str(), error.c_str());
    return false;
}

bool Reports::saveState(Draft& draft, const PortBugReportPlace& place) {
    const std::optional<std::filesystem::path> path = this->place(draft, kStateFile);
    if (!path) return true;
    switch (port_savestate_save_to(&place.portable, path->string().c_str())) {
    case 1: attach(draft, kStateFile, AttachmentRole::Reproduction, "Save state at the moment of the report"); return true;
    case -1:
        if (++busyFrames_ < kBusyFrames) return false;
        port_log("[bugreport] the game stayed busy; the report goes without a save state\n");
        return true;
    default: port_log("[bugreport] could not write the save state\n"); return true;
    }
}

void Reports::attachCaptures(Draft& draft) {
    if (const std::optional<std::filesystem::path> path = place(draft, kScreenFile))
        if (GXPC_WriteFramePng && GXPC_WriteFramePng(path->string().c_str()))
            attach(draft, kScreenFile, AttachmentRole::Screenshot, "The frame on screen");
    if (const std::optional<std::filesystem::path> path = place(draft, kSettingsFile)) {
        std::ofstream out(*path);
        for (char** e = PORT_ENVIRON; e && *e; e++)
            if (!std::strncmp(*e, "SMS_", 4)) out << *e << '\n';
        if (out.good()) {
            out.close();
            attach(draft, kSettingsFile, AttachmentRole::Context, "The port's settings in effect (SMS_* variables)");
        }
    }
    if (const std::optional<std::filesystem::path> path = place(draft, kLogFile)) {
        std::vector<char> tail(kLogTailBytes + 1);
        const int n = port_log_tail(tail.data(), int(tail.size()));
        std::ofstream out(*path, std::ios::binary);
        out.write(tail.data(), n);
        if (out.good()) {
            out.close();
            attach(draft, kLogFile, AttachmentRole::Context, "The log's last lines");
        }
    }
}

void Reports::addFacts(Draft& draft, const PortBugReportPlace& place) {
    if (GXPC_WindowTitle) draft.add_fact("build", GXPC_WindowTitle());
    const PortSaveStatePortable& p = place.portable;
    draft.add_fact("area", std::to_string(p.area));
    draft.add_fact("episode", std::to_string(p.episode));
    draft.add_fact("application state", std::to_string(place.appState));
    if (p.stageName[0]) draft.add_fact("stage", p.stageName);
    if (p.episodeName[0]) draft.add_fact("episode name", p.episodeName);
    draft.add_fact("playing in a level", place.inLevel ? "yes" : "no");
    if (!place.inLevel) return;
    char text[128];
    std::snprintf(text, sizeof text, "%.1f %.1f %.1f", p.pos[0], p.pos[1], p.pos[2]);
    draft.add_fact("Mario position", text);
    std::snprintf(text, sizeof text, "0x%08X", unsigned(p.status));
    draft.add_fact("Mario status", text);
    std::snprintf(text, sizeof text, "%.1f %.1f %.1f", p.cameraPos[0], p.cameraPos[1], p.cameraPos[2]);
    draft.add_fact("camera position", text);
}

void Reports::setReproduction(Draft& draft, const PortBugReportPlace& place) {
    lucent::bug_report::Reproduction r;
    const std::string executable = port_crash_executable();
    const char* image = port_dvd_image();
    const bool imageFile = image && std::filesystem::is_regular_file(image);
    if (!place.inLevel) {
        r.summary = "Starts the same build; the report was made outside play in a level, so it has no save state.";
        r.command = quoted(executable) + (imageFile ? " " + quoted(image) : "");
        r.steps = {"Run the command and go where the description says."};
    } else {
        r.summary = "Starts the same build in the report's area and loads the save state taken with it.";
        r.command = "SMS_WARP=" + std::to_string(place.portable.area) + "," + std::to_string(place.portable.episode) +
                    " SMS_WARP_DIRECT=1 SMS_LOAD_STATE=" + kStateFile + " " + quoted(executable) +
                    (imageFile ? " " + quoted(image) : "");
        r.steps = {"Run the command in this report's folder (SMS_LOAD_STATE names the state there).",
                   "The game warps to the area and loads the state once the level is ready: the moment of the report.",
                   "A build other than the report's loads only the state's place: Mario where he stood."};
    }
    draft.set_reproduction(std::move(r));
}

// The form over the held game until it is sent or cancelled.
void Reports::hold(Draft& draft, const std::string& where) {
    if (!GXPC_BugReportFormOpen || !GXPC_BugReportFormOpen(where.c_str())) {
        port_log("[bugreport] no window for the form; the report is dropped\n");
        return;
    }
    port_log("[bugreport] form open; the game is held\n");
    for (unsigned frame = 0;; frame++) {
        port_pad_held_frame(frame);
        const int state = GXPC_BugReportFormStep();
        if (state == kFormClosed) break;
        if (state != kFormSend || !draft.is_open()) continue;
        lucent::bug_report::PlayerText text;
        std::vector<char> typed(4096);
        GXPC_BugReportFormText(typed.data(), int(typed.size()));
        splitText(typed.data(), text);
        std::string error;
        if (const std::optional<std::filesystem::path> folder = draft.commit(text, error)) {
            port_log("[bugreport] saved %s\n", folder->string().c_str());
            GXPC_BugReportFormDone(1, ("Saved in " + folder->string()).c_str());
        } else {
            port_log("[bugreport] could not save the report: %s\n", error.c_str());
            GXPC_BugReportFormDone(0, error.c_str());
        }
    }
    port_log("[bugreport] form closed; the game goes on\n");
}

void Reports::run(const PortBugReportPlace& place) {
    const std::filesystem::path dir = root();
    if (!pruned_) {
        pruned_ = true;
        Draft::prune_abandoned(dir);
    }
    std::string error;
    std::optional<Draft> draft = Draft::open(dir, kApplication, std::chrono::system_clock::now(), error);
    if (!draft) {
        port_log("[bugreport] could not start a report in %s: %s\n", dir.string().c_str(), error.c_str());
        return;
    }
    if (place.inLevel && !saveState(*draft, place)) {
        request();  // the next frame, once the disc read is done
        return;
    }
    busyFrames_ = 0;
    attachCaptures(*draft);
    addFacts(*draft, place);
    setReproduction(*draft, place);
    hold(*draft, whereText(place));
}

}  // namespace
}  // namespace port::bugreport

extern "C" void port_bug_report_request(void) { port::bugreport::g_reports.request(); }
extern "C" int port_bug_report_take(void) { return port::bugreport::g_reports.take() ? 1 : 0; }
extern "C" void port_bug_report_run(const PortBugReportPlace* place) { port::bugreport::g_reports.run(*place); }
