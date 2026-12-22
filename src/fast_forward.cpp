// Port: A skips where the player cannot move Mario (port_fast_forward.h). The director's own
// catch-up loop runs the skipped ticks, so every object ends where its own code puts it.
#include "port_fast_forward.h"

#include <Player/MarioAccess.hpp>
#include <Player/MarioStatus.hpp>
#include <GC2D/ScrnFader.hpp>
#include <System/Application.hpp>
#include <System/MarDirector.hpp>
#include <System/MarioGamePad.hpp>

#include "port_platform.h"

namespace port {
namespace skip {
namespace {

// Simulation ticks per drawn frame while skipping.
const int kTicksPerFrame = 16;
// Two minutes of play at the most, whatever the game does.
const int kMaxTicks = 60 * 120;

// The title screen's demo stage (TMarDirector::mMap), where Mario's script is the title's.
const int kTitleMap = 0xf;

// Director game modes (TMarDirector::unk124).
enum { MODE_PLAY = 0, MODE_TALK_START = 1, MODE_TALK = 2, MODE_CAMERA_SHOT = 3, MODE_TALK_CAMERA = 4 };

bool marioScripted() {
    const u32 status = SMS_GetMarioStatus();
    return (status & MARIO_STATUS_TYPE_MASK) == MARIO_STATUS_TYPE_DEMO && status != MARIO_STATUS_READ_BILLBOARD;
}

// A conversation, a prompt, the pause menu, the map, or the stage being left.
bool waitsForPlayer(const TMarDirector& d) {
    switch (d.unk124) {
    case MODE_TALK_START:
    case MODE_TALK:
    case MODE_TALK_CAMERA:
        return true;
    default:
        break;
    }
    switch (d.mState) {
    case TMarDirector::STATE_PAUSE_MENU:
    case TMarDirector::STATE_GUIDE:
    case TMarDirector::STATE_CARD_SAVE:
    case TMarDirector::STATE_UNK9:
    case TMarDirector::STATE_UNK12:
        return true;
    default:
        return false;
    }
}

// Mario entering (2, 3), the stage-clear wait (7), or in play a camera shot or Mario's own script.
// The opening flyover (1) is retail's to skip; the title screen is no cutscene.
bool skippable(const TMarDirector& d) {
    if (d.mMap == kTitleMap || waitsForPlayer(d)) {
        return false;
    }
    switch (d.mState) {
    case TMarDirector::STATE_UNK2:
    case TMarDirector::STATE_UNK3:
    case TMarDirector::STATE_UNK7:
        return true;
    case TMarDirector::STATE_UNK4:
        return d.unk124 == MODE_CAMERA_SHOT || marioScripted();
    default:
        return false;
    }
}

// A fade that is still to start waits by drawn frames (TSMSFader::updateRequest), not by ticks:
// after a lost life it would hold the skip up for its two seconds.
void hastenFade() {
    TSMSFader& fader = *gpApplication.getFader();
    fader.mWipeRequest.unk8 -= (kTicksPerFrame - 1) / fader.mRate;
}

class FastForward {
public:
    int frameTicks(TMarDirector& d) {
        if (!m_on && skippable(d) && d.getGamePad()->testTrigger(JUTGamePad::A)) {
            // the press is spent here, not by what comes after the skip
            d.getGamePad()->resetButtons();
            m_on = true;
            m_ticks = 0;
            port_log("[skip] fast-forward from director state %d, mode %d, Mario status 0x%x\n", d.mState, d.unk124,
                     SMS_GetMarioStatus());
        }
        if (!m_on) {
            return 1;
        }
        hastenFade();
        return kTicksPerFrame;
    }

    bool carryOn(TMarDirector& d) {
        if (!m_on) {
            return true;
        }
        ++m_ticks;
        if (m_ticks < kMaxTicks && skippable(d)) {
            return true;
        }
        m_on = false;
        port_log("[skip] done after %d ticks: director state %d, mode %d, Mario status 0x%x\n", m_ticks, d.mState,
                 d.unk124, SMS_GetMarioStatus());
        return false;
    }

    bool active() const {
        return m_on;
    }

private:
    bool m_on = false;
    int m_ticks = 0;
};

FastForward g_fastForward;

} // namespace

int frameTicks(TMarDirector& director) {
    return g_fastForward.frameTicks(director);
}

bool carryOn(TMarDirector& director) {
    return g_fastForward.carryOn(director);
}

bool active() {
    return g_fastForward.active();
}

} // namespace skip
} // namespace port
