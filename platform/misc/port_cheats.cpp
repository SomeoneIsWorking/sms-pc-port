// The cheats: OPTIONS' Cheats page (port_settings.h) sets them, the decomp reads them (decomp-patches/port-03 to
// port-08, port-12 and port-13). Movement speed, jump height and coin multiplier are factors, low gravity a
// divisor: 1 is off. They last until the game closes.
#include "port_settings.h"

extern "C" {
int port_cheat_god_mode = 0;
int port_cheat_movement_speed = 1;
int port_cheat_jump_height = 1;
int port_cheat_infinite_lives = 0;
int port_cheat_infinite_fludd = 0;
int port_cheat_infinite_air = 0;
int port_cheat_low_gravity = 1;
int port_cheat_coin_multiplier = 1;
// Counts warps (the warp menu) and save state loads: play after one doesn't earn achievements (ext/achievements).
int port_play_unchecked = 0;

int GXPC_MultiplayerGuest(void);
}

namespace {

struct Value {
    const char* name;
    int value;
};
struct Cheat {
    int* flag;
    int count;
    Value values[5];
};
const Cheat kCheats[] = {
    {&port_cheat_god_mode, 2, {{"Off", 0}, {"On", 1}}},
    {&port_cheat_infinite_lives, 2, {{"Off", 0}, {"On", 1}}},
    {&port_cheat_infinite_fludd, 2, {{"Off", 0}, {"On", 1}}},
    {&port_cheat_infinite_air, 2, {{"Off", 0}, {"On", 1}}},
    {&port_cheat_movement_speed, 3, {{"Off", 1}, {"2x", 2}, {"4x", 4}}},
    {&port_cheat_jump_height, 5, {{"Off", 1}, {"2x", 2}, {"4x", 4}, {"6x", 6}, {"8x", 8}}},
    {&port_cheat_low_gravity, 3, {{"Off", 1}, {"Half", 2}, {"Quarter", 4}}},
    {&port_cheat_coin_multiplier, 4, {{"Off", 1}, {"2x", 2}, {"5x", 5}, {"10x", 10}}},
};

// The host's in a joined game, as the game's rules are.
int available() { return !GXPC_MultiplayerGuest(); }

template <int I> struct Access {
    static int count() { return kCheats[I].count; }
    static const char* name(int value) { return kCheats[I].values[value].name; }
    static int get() {
        for (int i = 0; i < count(); i++)
            if (kCheats[I].values[i].value == *kCheats[I].flag) return i;
        return 0;
    }
    static int set(int value) {
        *kCheats[I].flag = kCheats[I].values[value].value;
        return 1;
    }
};

template <int I> constexpr PortSetting cheat(const char* id, const char* name, const char* hint) {
    return {id, PORT_SETTINGS_PAGE_CHEATS, I, name, hint, 0, available, Access<I>::count, Access<I>::name, Access<I>::get, Access<I>::set};
}

const PortSetting kSettings[] = {
    cheat<0>("cheatGodMode", "God Mode", "Nothing hurts Mario."),
    cheat<1>("cheatInfiniteLives", "Infinite Lives", "A miss takes no life."),
    cheat<2>("cheatInfiniteFludd", "Infinite Water", "FLUDD never runs dry."),
    cheat<3>("cheatInfiniteAir", "Infinite Air", "Mario can stay under water for good."),
    cheat<4>("cheatMovementSpeed", "Movement Speed", "How fast Mario runs and swims."),
    cheat<5>("cheatJumpHeight", "Jump Height", "How high his jumps go."),
    cheat<6>("cheatLowGravity", "Low Gravity", "Mario falls slowly and his jumps go further."),
    cheat<7>("cheatCoinMultiplier", "Coin Multiplier", "How many coins each coin counts for."),
};

}  // namespace

extern "C" const PortSetting* port_cheat_settings(int* count) {
    *count = int(sizeof kSettings / sizeof kSettings[0]);
    return kSettings;
}
