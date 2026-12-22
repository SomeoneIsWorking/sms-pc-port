// Window title: the product's name and version and the commit, so a player can say in a report which
// build they are playing: "Super Mario Sunshine Revamped 1.0.0 (f5b6846)", with Super Mario Eclipse
// named when it is built in. The debug overlay (`) shows it too.
#include "port_platform.h"
#include "sms_product.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__has_include)
#if __has_include("sms_game_build.h")
#include "sms_game_build.h"
#endif
#endif
#ifndef SMS_GAME_BUILD
#define SMS_GAME_BUILD ""
#endif

extern "C" __attribute__((weak)) void GXPC_SetWindowTitle(const char* title);

// The title for `build`, the commit as ext.cmake names it (12 digits, "-eclipse" with Eclipse built in;
// "unknown" outside a git checkout).
extern "C" void port_window_title(char* out, size_t size, const char* build)
{
	char commit[16] = "";
	if (build && *build && strcmp(build, "unknown") != 0) {
		size_t n = strcspn(build, "-");
		if (n > 7)
			n = 7;
		memcpy(commit, build, n);
		commit[n] = '\0';
	}
#ifdef SMS_ECLIPSE
	const bool eclipse = true;
#else
	const bool eclipse = build && strstr(build, "-eclipse") != nullptr;
#endif
	int at = snprintf(out, size, SMS_PRODUCT_NAME " " SMS_PRODUCT_VERSION);
	if (at >= 0 && (size_t)at < size && *commit)
		at += snprintf(out + at, size - at, " (%s)", commit);
	if (at >= 0 && (size_t)at < size && eclipse)
		snprintf(out + at, size - at, " + Super Mario Eclipse");
}

extern "C" void port_window_title_init(void)
{
	char title[160];
	port_window_title(title, sizeof title, SMS_GAME_BUILD);
	port_log("[port] version: %s\n", title);
	if (GXPC_SetWindowTitle)
		GXPC_SetWindowTitle(title);
}
