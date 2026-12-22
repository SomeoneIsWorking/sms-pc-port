# Run under gdb with SMS_SKIP_MOVIES=1, SMS_WARP=1,5,0 and GATE_AP input.
# Check that cutscenes skip, that Bianco's portal is given its live picture
# (ext/portals), and that the gate's texture stays that picture while the
# portal's movie plays.
import gdb

GX_TF_RGB565 = 4
FRAMES = 30

state = {'gate': None, 'skipped': False, 'pointer': None, 'frames': 0}


def fail(message):
    print('portal: error: ' + message, flush=True)
    return True


def function_frame():
    frame = gdb.newest_frame()
    while frame.type() == gdb.INLINE_FRAME:
        frame = frame.older()
    return frame


class Load(gdb.Breakpoint):
    def stop(self):
        gate = gdb.parse_and_eval('this')
        if gate['mName'].string(encoding='cp932', errors='replace') == 'Gate':
            state['gate'] = int(gate)
            gdb.execute('set var TFlagManager::smInstance->mCardBools[112] |= 0x30')
        return False


class Played(gdb.FinishBreakpoint):
    def stop(self):
        player = gdb.parse_and_eval('ActivePlayer')
        if not int(gdb.parse_and_eval('port_skip_movies')):
            return fail('skip setting changed during playback')
        loop = int(player['playFlag']) & 1
        expected = 2 if loop else 3
        if int(player['state']) != expected:
            return fail('movie state %d; expected %d (loop=%d)' % (
                int(player['state']), expected, loop))
        if not loop:
            state['skipped'] = True
        return False


class Play(gdb.Breakpoint):
    def stop(self):
        player = gdb.parse_and_eval('ActivePlayer')
        if int(player['open']) and int(player['state']) in (1, 4):
            Played(function_frame(), internal=True)
        return False


class Drawn(gdb.FinishBreakpoint):
    def stop(self):
        gate = gdb.parse_and_eval('(TModelGate*)%d' % state['gate'])
        picture = gate['unk78']['mModel']['mModelData']['unkAC']['mResources'][0]
        size = int(gdb.parse_and_eval('(int)TPortalScene::kSize'))
        shown = (int(picture['format']), int(picture['width']), int(picture['height']))
        if shown != (GX_TF_RGB565, size, size):
            return fail('the gate shows a texture of format %d, %dx%d' % shown)
        pointer = (int(picture.address) + int(picture['imageDataOffset'])) & 0xffffffff
        if state['pointer'] not in (None, pointer):
            return fail('the picture was replaced')
        state['pointer'] = pointer
        if not int(gdb.parse_and_eval('ActivePlayer.dispTextureSet')):
            return False
        state['frames'] += 1
        if state['frames'] < FRAMES:
            return False
        if not state['skipped']:
            return fail('no cutscene was skipped')
        print('portal: PASS: cutscenes skipped, live picture (%dx%d) kept over %d frames of the movie'
              % (size, size, FRAMES), flush=True)
        return True


class Perform(gdb.Breakpoint):
    def stop(self):
        if state['gate'] == int(gdb.parse_and_eval('this')) and int(gdb.parse_and_eval('cue')) & 8:
            Drawn(function_frame(), internal=True)
        return False


Load('TModelGate::loadAfter')
Play('THPPlayerPlay')
Perform('TModelGate::perform')
