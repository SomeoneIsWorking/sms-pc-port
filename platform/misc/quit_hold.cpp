// Holds the game under the quit prompt (port_quit_hold.h).
#include "port_quit_hold.h"
#include "port_platform.h"
#include "pad/pad.h"

#include <cstdlib>
#include <cstring>

extern "C" __attribute__((weak)) int GXPC_QuitPromptStep(void);

namespace {

bool online()
{
	const char* mode = getenv("SMS_MULTIPLAYER");
	return mode && *mode && strcmp(mode, "0") != 0 && strcmp(mode, "off") != 0;
}

} // namespace

extern "C" void port_quit_hold(void)
{
	if (!GXPC_QuitPromptStep || online())
		return;
	unsigned frame = 0;
	while (GXPC_QuitPromptStep())
		port_pad_held_frame(frame++);
	if (frame)
		port_log("[quit] cancelled; the game goes on after %u held frames\n", frame);
}
