#!/usr/bin/env python3
"""Check that A skips a cutscene's camera shot during play (demo-skip-01).

Run from the port checkout; --disc accepts a GMSE01 image (ISO or RVZ) or an
extracted files folder. Inside gdb, this script warps to Sirena Beach episode
1 and starts the hotel's rise the way the Phantamanta's defeat does
(TMapEventSirenaSink::unk64): a camera shot of the hotel rising, then one of
its Shine appearing. A is pressed every 40 fields (SMS_AUTOPRESS, the
player's input path). Each shot the director ends (TMarDirector::
updateGameMode in mode 3) is reported with the frames its camera still had
to run; a shot ended with frames left was skipped. The check passes when a
shot is skipped and the director is back in play (mode 0) afterwards. Each
report names the director's frame count (TMarDirector::unk5C).

--negative presses nothing: every shot must then run to its end (this checks
that the check can fail). Prints "demo skip: PASS" or "demo skip: FAIL".
"""
import os

try:
    import gdb
except ImportError:
    gdb = None

MODE_PLAY, MODE_CAMERA_DEMO = 0, 3


def install_breakpoints():
    negative = os.environ.get('DEMO_SKIP_NEGATIVE') == '1'
    state = dict(visits=0, mode=None, shot=None, rest=None, ends=[], back_in_play=False, done=False, after=0)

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
            if mode == MODE_CAMERA_DEMO:
                if state['mode'] == MODE_CAMERA_DEMO and shot != state['shot']:
                    state['ends'].append(state['rest'])
                    report('shot %d ended with %d frames left at director frame %d' %
                           (state['shot'], state['rest'], int(value('this->unk5C'))))
                state['rest'] = int(value('gpCamera->mCameraDemo->mRemainingFrames'))
            elif state['mode'] == MODE_CAMERA_DEMO:
                state['ends'].append(state['rest'])
                report('shot %d ended with %d frames left at director frame %d; back to mode %d' %
                       (state['shot'], state['rest'], int(value('this->unk5C')), mode))
                state['back_in_play'] = mode == MODE_PLAY
            state['mode'], state['shot'] = mode, shot
            if state['back_in_play'] and len(state['ends']) >= 1:
                skipped = [r for r in state['ends'] if r > 0]
                ok = (not skipped) if negative else bool(skipped)
                report('%s%s: %d shot(s), %d skipped' % ('PASS' if ok else 'FAIL',
                                                         ' (negative)' if negative else '',
                                                         len(state['ends']), len(skipped)))
                state['done'] = True
            return False

    Watch('TMapEventSirenaSink::watch', internal=True)
    Mode('TMarDirector::updateGameMode', internal=True)


def main():
    import argparse
    import subprocess
    import regress

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--disc', help='GMSE01 image or extracted files folder')
    parser.add_argument('--build', default='build/linux-64')
    parser.add_argument('--negative', action='store_true', help='press nothing; expects no shot skipped')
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
