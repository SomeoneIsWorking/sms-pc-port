#ifndef PORT_BUG_REPORT_H
#define PORT_BUG_REPORT_H

// The in-game bug report (platform/bugreport): the BUG_REPORT key (keyboard B)
// freezes the game under a form, and Send writes a lucent::bug_report folder to
// <data>/sms-port/bug-reports: the frame, where the game was, the settings, the
// log's tail and, in a level, a save state that Reproduction.command loads.
//
// Who calls what: the controls (platform/pad) ask; the game takes the request
// at the top of its frame loop (patch bug-report-01) and runs the report there,
// between frames, as it takes a save state.

#include "port_savestate.h"

#ifdef __cplusplus
extern "C" {
#endif

// BUG_REPORT pressed.
void port_bug_report_request(void);
// The game, once a frame: 1 when a report was asked for.
int port_bug_report_take(void);

// Where the game is, from the game.
typedef struct PortBugReportPlace {
	int inLevel;  // playing in a stage: `portable` holds Mario and a state can be saved
	int appState; // TApplication::mAppState
	// the area and episode always, the stage's names in a stage, the rest in a level
	PortSaveStatePortable portable;
} PortBugReportPlace;

// Holds the game, its last frame on screen, until the form is sent or
// cancelled. In a level with the game busy (a disc read under way) it asks
// again for the next frame instead, as a save state does, up to half a second.
void port_bug_report_run(const PortBugReportPlace* place);

#ifdef __cplusplus
}
#endif

#endif
