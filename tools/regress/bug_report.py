#!/usr/bin/env python3
"""Check the in-game feedback (plans 0010 and 0017) end to end, through the player's input path.

Run from the port checkout; --disc accepts a GMSE01 image (ISO or RVZ) or an
extracted files folder. The first run starts in Delfino Plaza
(SMS_WARP=1,0 SMS_WARP_DIRECT=1) in a hidden window, walks Mario forward,
presses BUG_REPORT (keyboard B, SMS_AUTOPRESS), types into the
form as SDL text and key events (SMS_AUTOTYPE), sends it and closes
the confirmation. The report folder must hold report.json with the typed
words, the frame, the save state, the settings and the log, and a
Reproduction.command. The second run executes that command in the report's
folder and must load the state exactly.

Outputs, in --work: run.log and replay.log, the window as the player saw it
while the game was held (shots/window-held00035.ppm: the filled form,
window-held00070.ppm: where the report went), the game before the press and
after the form closed (shots/field*.ppm), the replay's frames around the load
(replay-shots/), and bug-reports/ with the report. Prints "bug report: PASS" or "bug report: FAIL <why>".
"""
import argparse
import json
import os
import shlex
import shutil
import subprocess
import time

import regress

PRESS_FIELD = 1500
WORDS = 'Spray droplets judder near the fountain. They jump back a little every few frames, more of them the longer it sprays.'
SUMMARY = WORDS[:WORDS.rfind(' ', 0, 101)] + '...'
TYPING = '|'.join(['10:' + WORDS, '40:{ENTER}', '80:{ENTER}'])
EXPECTED_FILES = ('screen.png', 'state.smsstate', 'settings.txt', 'log.txt')


def window_env(save, shots):
    env = regress.base_env(save, shots)
    env.update(SMS_HEADLESS='0', SMS_HIDDEN_WINDOW='1', SMS_WINDOW_SIZE='960x720', SMS_FRAME_RATE='30')
    return env


def run_until(command, env, cwd, log_path, done, timeout):
    """Runs `command` until `done(log text)` holds or `timeout` seconds pass; the log's text."""
    with open(log_path, 'wb') as log:
        process = subprocess.Popen(command, cwd=cwd, env=env, stdout=log, stderr=subprocess.STDOUT,
                                   stdin=subprocess.DEVNULL, start_new_session=True)
        deadline = time.monotonic() + timeout
        text = ''
        while time.monotonic() < deadline and process.poll() is None:
            time.sleep(1)
            with open(log_path, errors='replace') as current:
                text = current.read()
            if done(text):
                break
        regress.kill_group(process)
    with open(log_path, errors='replace') as current:
        return current.read()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--disc', help='GMSE01 image or extracted files folder')
    parser.add_argument('--build', default='build/linux-64')
    parser.add_argument('--work', default='scratch/bug-report')
    parser.add_argument('--timeout', type=int, default=300, help='seconds per run')
    args = parser.parse_args()
    disc = args.disc or regress.find_disc()
    if not disc or not os.path.exists(disc):
        parser.error('supply a GMSE01 image or extracted files folder with --disc')
    exe = os.path.abspath(os.path.join(args.build, 'sms'))
    if not os.path.isfile(exe):
        parser.error('build %s first' % exe)
    work = os.path.abspath(args.work)
    shutil.rmtree(work, ignore_errors=True)
    save, shots, reports = (os.path.join(work, d) for d in ('card-a', 'shots', 'bug-reports'))
    for d in (save, shots):
        os.makedirs(d)

    def fail(why):
        print('bug report: FAIL ' + why, flush=True)
        return 1

    env = window_env(save, shots)
    after = PRESS_FIELD + 200
    env.update(SMS_WARP='1,0', SMS_WARP_DIRECT='1',
               SMS_AUTOPRESS='STICK_UP@1300+120,BUG_REPORT@%d+4' % PRESS_FIELD, SMS_AUTOTYPE=TYPING,
               SMS_WINDOW_SHOTS='h35,h70', SMS_SHOTS='%d,%d' % (PRESS_FIELD - 20, after))
    log = run_until([exe, os.path.abspath(disc)], env, regress.ROOT, os.path.join(work, 'run.log'),
                    lambda text: 'form closed' in text and 'captured field %d ' % after in text,
                    args.timeout)
    if '[bugreport] form closed' not in log:
        return fail('the form never closed; see run.log')
    folders = sorted(f for f in os.listdir(reports) if not f.endswith('.draft')) if os.path.isdir(reports) else []
    if len(folders) != 1:
        return fail('expected one report in %s, found %s' % (reports, folders))
    folder = os.path.join(reports, folders[0])
    with open(os.path.join(folder, 'report.json')) as f:
        report = json.load(f)
    if report.get('summary') != SUMMARY or report.get('description') != WORDS:
        return fail('the report has %r / %r, not the typed words' % (report.get('summary'), report.get('description')))
    attached = {a.get('file') for a in report.get('attachments', [])}
    missing = [f for f in EXPECTED_FILES if f not in attached or not os.path.isfile(os.path.join(folder, f))]
    if missing:
        return fail('attachments missing: %s' % ', '.join(missing))
    command = report.get('reproduction', {}).get('command', '')
    if 'SMS_LOAD_STATE=' not in command:
        return fail('no replay command: %r' % command)
    print('bug report: saved %s with %s' % (folder, ', '.join(sorted(attached))), flush=True)
    print('bug report: replay command: ' + command, flush=True)

    # the replay: the command's variables over a quiet test environment, in the report's folder
    replay_shots = os.path.join(work, 'replay-shots')
    os.makedirs(replay_shots)
    replay = window_env(os.path.join(work, 'replay-card'), replay_shots)
    words = shlex.split(command)
    while words and '=' in words[0] and not words[0].startswith('/'):
        name, value = words.pop(0).split('=', 1)
        replay[name] = value
    replay['SMS_SHOTS'] = '1400,1700,2000,2300'

    def loaded_and_shown(text):
        # the first capture after the load may fall in its fade-in
        at = text.find(' exactly\n')
        return at >= 0 and text[at:].count('captured field') >= 2

    replay_log = run_until(words, replay, folder, os.path.join(work, 'replay.log'), loaded_and_shown, args.timeout)
    if 'SMS_LOAD_STATE: loading' not in replay_log:
        return fail('the replay never asked for the state; see replay.log')
    if ' exactly\n' not in replay_log:
        return fail('the replay did not load the state exactly; see replay.log')
    print('bug report: PASS (the replay loaded the state exactly)', flush=True)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
