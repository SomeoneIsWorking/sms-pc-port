// Holds the game under the quit prompt (port_quit_hold.h).
#include "port_quit_hold.h"
#include "port_lan.h"
#include "port_platform.h"
#include "pad/pad.h"

extern "C" __attribute__((weak)) int GXPC_QuitPromptStep(void);

extern "C" void port_quit_hold(void)
{
	if (!GXPC_QuitPromptStep || port_multiplayer_role())
		return;
	unsigned frame = 0;
	while (GXPC_QuitPromptStep())
		port_pad_held_frame(frame++);
	if (frame)
		port_log("[quit] cancelled; the game goes on after %u held frames\n", frame);
}
