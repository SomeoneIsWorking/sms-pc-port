#ifndef SMS_MP_PACKET_H
#define SMS_MP_PACKET_H

// What every multiplayer packet starts with, for the session (mp_net.cpp) and
// for looking for games (mp_browse.cpp).

#include "mp_wire.h"

namespace mp {

constexpr uint32_t kMagic    = 0x504D4D53; // "SMMP"
constexpr uint16_t kProtocol = 2;
enum PacketType : uint8_t {
	PK_PROBE = 1,
	PK_INFO,
	PK_CONNECT,
	PK_ACCEPT,
	PK_REJECT,
	PK_DATA,
	PK_BYE,
	PK_CHALLENGE,
};
// A PROBE is at least this long, and an INFO never longer than the PROBE, so
// answering sends no more than it took to ask (no use for flooding someone else).
constexpr size_t kProbeSize = 200;

inline void header(Writer& w, PacketType type)
{
	w.u32(kMagic);
	w.u16(kProtocol);
	w.u8(type);
}

} // namespace mp

#endif
