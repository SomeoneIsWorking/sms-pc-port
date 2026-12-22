#ifndef SMS_MP_SESSION_H
#define SMS_MP_SESSION_H

// Sessions begun and ended from the game's menu (mp_lan.cpp), taken up by the
// controller (mp_controller.cpp) at the game's next frame (mpg_take_change).

#include "../net/mp_net.h"

#include <string>

namespace mp {

// This game's configuration for a role, as its settings and build say;
// `address` is the host to join. False when a setting is wrong (cfg->address says which).
bool sessionConfig(MpConfig* cfg, MpRole role, const char* address);

// Hosts, joins `host`'s game, or with MP_ROLE_OFF ends the session.
void askSession(const MpConfig& cfg, const std::string& host);

} // namespace mp

#endif
