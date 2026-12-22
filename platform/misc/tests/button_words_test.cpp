// Buttons named in words become glyphs (src/button_words.cpp): single messages, then a whole message
// file, which is rewritten once and left alone while the prompts are the game's own. With a path, prints
// that file's messages that changed.
#include "port_button_words.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {
int g_style = 1;
int g_keys  = 0;
int g_failed = 0;

void check(const std::string& in, const std::string& want, int stick = 1) {
    std::vector<char> b(in.begin(), in.end());
    b.push_back(0);
    port_button_words_text(b.data(), stick);
    const std::string got(b.data(), strnlen(b.data(), b.size()));
    // control codes may hold zeros: compare the wanted bytes
    if (memcmp(b.data(), want.c_str(), want.size() + 1)) {
        printf("FAIL %s\n  got  %s\n  want %s\n", in.c_str(), got.c_str(), want.c_str());
        g_failed++;
    }
}

void put32(std::vector<uint8_t>& f, uint32_t v) {
    for (int s = 24; s >= 0; s -= 8) f.push_back(uint8_t(v >> s));
}

std::vector<uint8_t> file(const std::string& message) {
    std::vector<uint8_t> f;
    for (char c : std::string("MESGbmg1")) f.push_back(uint8_t(c));
    put32(f, 4);  // the size in 32-byte units
    put32(f, 2);
    f.resize(0x20);
    for (char c : std::string("INF1")) f.push_back(uint8_t(c));
    put32(f, 0x20);
    put32(f, 1 << 16 | 4);
    put32(f, 0);
    put32(f, 1);
    f.resize(0x40);
    for (char c : std::string("DAT1")) f.push_back(uint8_t(c));
    put32(f, 0x40);
    f.push_back(0);
    f.insert(f.end(), message.begin(), message.end());
    f.resize(0x80);
    return f;
}

const char* text(const std::vector<uint8_t>& f) { return reinterpret_cast<const char*>(&f[0x49]); }

int show(const char* path) {
    std::ifstream in(path, std::ios::binary);
    std::vector<char> f((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const std::vector<char> was = f;
    if (f.size() < 0x40) return 1;
    port_button_words(f.data());
    for (size_t i = 0x20; i + 1 < f.size(); i++) {
        if (f[i] == was[i]) continue;
        size_t a = i;
        while (a > 0x20 && was[a - 1]) a--;
        printf("--- %s\n+++ %s\n", &was[a], &f[a]);
        i = a + strlen(&was[a]);
    }
    return 0;
}
}  // namespace

extern "C" int GXPC_ButtonPromptStyle(void) { return g_style; }
extern "C" int GXPC_ButtonPromptsAreKeys(void) { return g_keys; }

int main(int argc, char** argv) {
    if (argc > 1) return show(argv[1]);
    check("Press the X Button to switch", "Press + to switch");
    check("press the A\nButton to continue\nwithout", "press @\nto continue\nwithout");
    check("Remember, the\nA Button is key!", "Remember, \n@ is key!");
    check("try\npressing the Y Button.", "try\npressing \xA5.");
    check("Memory Card or the\nPOWER Button.", "Memory Card or the\nPOWER Button.");
    check("Tilt the\nControl Stick\nback", "Tilt the\nLeft Stick\nback");
    check("the Control\nStick to swim", "the Left\nStick to swim");
    check("the Control Stick", "the Control Stick", 0);
    check(std::string("\x1a\x05\x00\x00\x02the R Button", 17), std::string("\x1a\x05\x00\x00\x02>", 6));
    check("bathe A Buttons", "bathe A Buttons");
    check("Control Stick:Select  \x1b" "CC[64FF64]@\x1b" "FX[18]\x1bGC[FFFFFF]Button:Set",
          "Left Stick:Select  \x1b" "CC[64FF64]@\x1b" "FX[18]\x1bGC[FFFFFF]:Set");
    check("No @ Buttons, no # here", "No @ Buttons, no # here");

    std::vector<uint8_t> f = file("Hit the Z Button");
    g_style = 0;
    port_button_words(f.data());
    if (strcmp(text(f), "Hit the Z Button")) g_failed++, printf("FAIL the game's own prompts: %s\n", text(f));
    g_style = 1;
    port_button_words(f.data());
    port_button_words(f.data());
    if (strcmp(text(f), "Hit $")) g_failed++, printf("FAIL file: %s\n", text(f));
    printf("button words: %s\n", g_failed ? "FAIL" : "PASS");
    return g_failed != 0;
}
