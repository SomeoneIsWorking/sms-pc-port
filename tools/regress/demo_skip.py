#!/usr/bin/env python3
"""Check that A skips a cutscene during play by fast-forwarding it (demo-skip-01, src/fast_forward.cpp).

Run from the port checkout; --disc accepts a GMSE01 image (ISO or RVZ) or an
extracted files folder. Inside gdb, this script warps to Sirena Beach episode
1 and starts the hotel's rise the way the Phantamanta's defeat does
(TMapEventSirenaSink::unk64): a camera shot of the hotel rising, then one of
its Shine appearing. A is pressed every 40 fields (SMS_AUTOPRESS, the
player's input path). For each shot the director runs (TMarDirector::
updateGameMode in mode 3) it reports the simulation ticks it took
(TMarDirector::unk5C) and the game frames it took (TMarDirector::direct calls). A skipped
shot still runs every tick to its natural end, in far fewer frames. The check
passes when a shot ran at least 8 ticks a game frame (the game itself runs at
most 4: 30 fps, a frame's time of 20 at 5 a tick), the director is back in play
(mode 0) afterwards, and the hotel's Shine (taken from TShine::
appearWithTimeCallback) has landed: collectable (STATE_UNK11) with collision
on, as at the natural end of its flight.

--negative presses nothing: every shot must then run at the game's own rate (this checks that the check can fail). Prints "demo skip: PASS" or
"demo skip: FAIL".
"""
import os

try:
    import gdb
except ImportError:
    gdb = None

MODE_PLAY, MODE_CAMERA_DEMO = 0, 3
SHINE_LANDED = 0x11  # TShine::STATE_UNK11
HIT_FLAG_NO_COLLISION = 0x1
# twice the most simulation ticks a game frame runs without a skip (4, at 30 fps)
FAST_TICKS_PER_FRAME = 8


def install_breakpoints():
    negative = os.environ.get('DEMO_SKIP_NEGATIVE') == '1'
    state = dict(visits=0, mode=None, shot=None, rest=None, ends=[], back_in_play=False, done=False, after=0,
                 start=0, frames=0, copies=0, shine=None)

    def report(message):
        print('demo skip: ' + message, flush=True)

    def value(expression):
        return gdb.parse_and_eval(expression)

    class Watch(gdb.Breakpoint):
        def stop(self):
            state['visits'] += 1
            if state['visits'] == 150:
                gdb.execute('set var this->unk64 = 1')
                report('hotel rise started')
            return False

    class Mode(gdb.Breakpoint):
        def stop(self):
            if state['done']:
                # some play after the verdict, for captures of it
                state['after'] += 1
                return state['after'] >= 60
            mode = int(value('this->unk124'))
            shot = int(value('this->unk24D'))
            ticks = int(value('this->unk5C'))
            frame = state['copies']
            ended = state['mode'] == MODE_CAMERA_DEMO and (mode != MODE_CAMERA_DEMO or shot != state['shot'])
            if ended:
                spent, drawn = ticks - state['start'], frame - state['frames']
                state['ends'].append((spent, drawn))
                report('shot %d ran %d ticks in %d frames (%d frames left on its camera); now mode %d' %
                       (state['shot'], spent, drawn, state['rest'], mode))
                state['back_in_play'] = mode == MODE_PLAY
            if mode == MODE_CAMERA_DEMO:
                if state['mode'] != MODE_CAMERA_DEMO or shot != state['shot']:
                    state['start'], state['frames'] = ticks, frame
                state['rest'] = int(value('gpCamera->mCameraDemo->mRemainingFrames'))
            state['mode'], state['shot'] = mode, shot
            if state['back_in_play'] and state['ends']:
                fast = [e for e in state['ends'] if e[1] and e[0] >= FAST_TICKS_PER_FRAME * e[1]]
                landed = False
                if state['shine'] is not None:
                    shine = '((TShine*)%d)' % state['shine']
                    shine_state = int(value(shine + '->mState'))
                    solid = not (int(value(shine + '->mHitFlags')) & HIT_FLAG_NO_COLLISION)
                    landed = shine_state == SHINE_LANDED and solid
                    report('the Shine is in state 0x%x, collision %s' % (shine_state, 'on' if solid else 'off'))
                ok = ((not fast) if negative else bool(fast)) and landed
                report('%s%s: %d shot(s), %d fast-forwarded' % ('PASS' if ok else 'FAIL',
                                                                ' (negative)' if negative else '',
                                                                len(state['ends']), len(fast)))
                state['done'] = True
            return False

    class ShineFlight(gdb.Breakpoint):
        def stop(self):
            state['shine'] = int(value('param_1'))
            return False

    class Copy(gdb.Breakpoint):
        def stop(self):
            state['copies'] += 1
            return False

    Watch('TMapEventSirenaSink::watch', internal=True)
    Copy('TMarDirector::direct', internal=True)
    ShineFlight('TShine::appearWithTimeCallback', internal=True)
    Mode('TMarDirector::updateGameMode', internal=True)


def main():
    import argparse
    import subprocess
    import regress

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--disc', help='GMSE01 image or extracted files folder')
    parser.add_argument('--build', default='build/linux-64')
    parser.add_argument('--negative', action='store_true', help='press nothing; expects no shot fast-forwarded')
    parser.add_argument('--work', default='scratch/demo-skip')
    parser.add_argument('--shots', help='SMS_SHOTS fields to capture (XFB, into --work)')
    parser.add_argument('--timeout', type=int, default=400)
    args = parser.parse_args()
    disc = args.disc or regress.find_disc()
    if not disc or not os.path.exists(disc):
        parser.error('supply a GMSE01 image or extracted files folder with --disc')
    exe = os.path.abspath(os.path.join(args.build, 'sms'))
    if not os.path.isfile(exe):
        parser.error('build %s first' % exe)
    work = os.path.abspath(args.work)
    save = os.path.join(work, 'save')
    os.makedirs(save, exist_ok=True)
    env = regress.base_env(save, work if args.shots else None)
    presses = '' if args.negative else ',' + ','.join('A@%d+4' % f for f in range(3700, 12000, 40))
    env.update(SMS_WARP='6,0', SMS_AUTOPRESS=regress.GATE_AP + presses,
               DEMO_SKIP_NEGATIVE='1' if args.negative else '0')
    if args.shots:
        env['SMS_SHOTS'] = args.shots
    command = regress.GDB + ['-x', os.path.abspath(__file__), '-ex', 'run', '--args', exe, os.path.abspath(disc)]
    log_path = os.path.join(work, 'run.log')
    with open(log_path, 'wb') as log:
        process = subprocess.Popen(command, cwd=regress.ROOT, env=env, stdout=log, stderr=subprocess.STDOUT,
                                   stdin=subprocess.DEVNULL, start_new_session=True)
        try:
            process.wait(timeout=args.timeout)
        except subprocess.TimeoutExpired:
            regress.kill_group(process)
    with open(log_path, errors='replace') as log:
        lines = [line for line in log.read().splitlines() if line.startswith('demo skip:')]
    for line in lines:
        print(line, flush=True)
    passed = any(line.startswith('demo skip: PASS') for line in lines)
    if not lines:
        print('demo skip: no report; see ' + log_path)
    return 0 if passed else 1


if gdb is not None:
    install_breakpoints()
elif __name__ == '__main__':
    raise SystemExit(main())
