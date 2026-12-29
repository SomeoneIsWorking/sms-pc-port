"""What the checks in this folder start the game with: a stage at once (SMS_WARP_DIRECT), no window, sound,
settings file or texture packs, and the deterministic clock."""
import os
import signal

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HERE = os.path.join(ROOT, 'tools', 'regress')
DISC_EXTS = ('iso', 'gcm', 'ciso')
GDB = ['gdb', '-q', '-batch', '-nx',
       '-ex', 'set debuginfod enabled off', '-ex', 'set pagination off', '-ex', 'set confirm off',
       '-ex', 'handle SIGSEGV stop', '-ex', 'handle SIG34 nostop noprint',
       '-ex', 'handle SIGPIPE nostop noprint']


def find_disc():
    # rom/ (as run.sh), then the decomp's orig/ folder, then a sibling
    # sms-english clone's (this machine's layout).
    for d in (os.path.join(ROOT, 'rom'), os.path.join(ROOT, 'decomp', 'orig', 'GMSE01'),
              os.path.join(os.path.dirname(ROOT), 'sms-english', 'orig', 'GMSE01')):
        if os.path.isdir(d):
            found = sorted(f for f in os.listdir(d) if f.rsplit('.', 1)[-1].lower() in DISC_EXTS)
            if len(found) == 1:
                return os.path.join(d, found[0])
    return None


def base_env(save_dir, shot_dir=None):
    env = {k: v for k, v in os.environ.items() if not k.startswith('SMS_')}
    env.update({
        'SMS_SETTINGS': os.path.join(HERE, 'empty-settings.txt'),
        'SMS_TEXTURE_PACKS': '0',
        'SMS_FRAME_RATE': '30',
        'SMS_HEADLESS': '1',
        'SMS_AUDIO': '0',
        'SMS_SKIP_MOVIES': '1',
        'SMS_VI_DETERMINISTIC': '1',
        'SMS_QUIET_STUBS': '1',
        'SMS_WARP_DIRECT': '1',
        'SMS_SAVE_DIR': save_dir,
    })
    if shot_dir:
        env['SMS_SHOT_DIR'] = shot_dir
    return env


def kill_group(p):
    try:
        os.killpg(p.pid, signal.SIGKILL)
    except ProcessLookupError:
        pass
    p.wait()
