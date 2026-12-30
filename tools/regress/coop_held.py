#!/usr/bin/env python3
"""Check that two players at one Blooper do not crash the game (docs/issues/0032).

In Ricco Harbor's first episode, with a second player in, the script puts
player 2 at the Blooper's mouth, pulling it, and asks the game whether player 1
may take it. It then hands the mouth to player 1 all the same, and later leaves
player 2 carried by no one: they must let go each time.
"""
import math
import os

try:
    import gdb
except ImportError:
    gdb = None

PULLING = 'MARIO_STATUS_PULLING'
TAKEN = 'MARIO_STATUS_TAKEN'


def install_breakpoints():
    state = dict(boss=None, frame=0)
    ONE = "'(anonymous namespace)::s_p1'.mario"
    TWO = "'(anonymous namespace)::s_p2'.mario"

    def value(expression):
        return int(gdb.parse_and_eval(expression))

    def put(expression):
        gdb.execute('set var ' + expression)

    def expect(condition, message):
        if not condition:
            raise gdb.GdbError('coop_held: FAIL ' + message)

    def may_take(player):
        # the mouth a step in front of them
        angle = value('(int)%s->mFaceAngle.y' % player) * math.pi / 0x8000
        for axis, step in (('x', math.sin(angle)), ('y', 0), ('z', math.cos(angle))):
            put('((THitActor*)%#x)->mPosition.%s = %s->mPosition.%s + %f' % (state['mouth'], axis, player, axis, 50 * step))
        return value('(int)((TMario*)%s)->isTakeSituation((THitActor*)%#x)' % (player, state['mouth'])) & 1

    def pull(player):
        put('%s->mHeldObject = (TTakeActor*)%#x' % (player, state['mouth']))
        put('((TTakeActor*)%#x)->mHolder = %s' % (state['mouth'], player))
        put('%s->mStatus = %#x' % (player, STATUS[PULLING]))

    def status(player):
        return value('%s->mStatus' % player)

    def stolen():
        state['mouth'] = value('(long)((TBossGesso*)%#x)->mBeak' % state['boss'])
        expect(may_take(ONE), 'player 1 cannot take a free mouth')
        pull(TWO)
        state['taken'] = may_take(ONE)
        pull(ONE)

    def let_go():
        expect(status(TWO) != STATUS[PULLING], 'player 2 pulls nothing')
        expect(not state['taken'], 'player 1 may take what player 2 holds')
        put('%s->mStatus = %#x' % (TWO, STATUS[TAKEN]))

    def carried():
        expect(status(TWO) != STATUS[TAKEN], 'player 2 is carried by no one')
        print('coop_held: PASS', flush=True)
        gdb.execute('kill')
        gdb.execute('quit')

    steps = {60: stolen, 65: let_go, 70: carried}

    class Boss(gdb.Breakpoint):
        def stop(self):
            state['boss'] = value('this')
            return False

    class Frame(gdb.Breakpoint):
        def stop(self):
            if state['boss'] is None or not value(TWO) or not value("'(anonymous namespace)::s_active'"):
                return False
            state['frame'] += 1
            return state['frame'] in steps

    STATUS = {name: value('(unsigned)' + name) for name in (PULLING, TAKEN)}
    Boss("*'TBossGesso::init'")
    Frame("*'TMarDirector::direct'")
    gdb.execute('run')
    while gdb.selected_inferior().pid:
        step = steps.get(state['frame'])
        if step is None or gdb.selected_thread().is_running():
            break
        frame = state['frame']
        if state.get('done') == frame:  # stopped by a fault, not by a step
            gdb.execute('bt 6')
            expect(False, 'the game stopped after step %d' % frame)
        state['done'] = frame
        step()
        gdb.execute('continue')


def main():
    import argparse
    import subprocess
    import tempfile
    import game_run

    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--disc', help='GMSE01 image or extracted files folder')
    parser.add_argument('--exe', default='build/linux-64/sms', help='the game to check')
    parser.add_argument('--timeout', type=int, default=240)
    args = parser.parse_args()
    disc = args.disc or game_run.find_disc()
    if not disc or not os.path.exists(disc):
        parser.error('supply a GMSE01 image or extracted files folder with --disc')
    with tempfile.TemporaryDirectory(dir=os.path.join(game_run.ROOT, 'build')) as save:
        env = game_run.base_env(save)
        env.update(SMS_WARP='3,0,1', SMS_COOP='1', SMS_COOP_TEST_JOIN='30')
        command = game_run.GDB + ['-x', os.path.abspath(__file__), '--args', os.path.abspath(args.exe),
                                  os.path.abspath(disc)]
        process = subprocess.Popen(command, cwd=game_run.ROOT, env=env, stdout=subprocess.PIPE,
                                   stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, text=True, errors='replace',
                                   start_new_session=True)
        try:
            output = process.communicate(timeout=args.timeout)[0]
        except subprocess.TimeoutExpired:
            game_run.kill_group(process)
            output = process.stdout.read() + '\ncoop_held: FAIL timed out'
    if 'coop_held: PASS' in output:
        print('PASS')
        return 0
    print(output[-3000:])
    return 1


if gdb is not None:
    install_breakpoints()
elif __name__ == '__main__':
    raise SystemExit(main())
