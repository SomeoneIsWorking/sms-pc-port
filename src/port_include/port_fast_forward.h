#ifndef PORT_FAST_FORWARD_H
#define PORT_FAST_FORWARD_H

// A skips a stretch where the player cannot move Mario (src/fast_forward.cpp): the director runs
// many simulation ticks per drawn frame, sound effects held back, until Mario can move again or the
// game waits for the player. TMarDirector::direct calls these (patch zzzzzzzzzzzz-demo-skip-01).

class TMarDirector;

namespace port {
namespace skip {

// At the top of a stage frame: starts on A where the player cannot move Mario. The factor the
// frame's time is multiplied by (1 when not skipping).
int frameTicks(TMarDirector& director);
// After each simulation tick: false once the stretch is over; the frame then ends with its draw.
bool carryOn(TMarDirector& director);
// Whether ticks are being skipped through now (their sound effects are held back).
bool active();

} // namespace skip
} // namespace port

#endif
