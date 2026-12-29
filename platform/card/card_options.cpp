// The memory card's options (port_card_options.h). The card is a host folder, so its questions and
// waits are the game's own; these say whether the game keeps them.
#include "port_card_options.h"

#include <cstdlib>
#include <cstring>

namespace port::card {
namespace {

// No questions and no waits unless settings.txt or the environment says otherwise.
inline constexpr bool kDefaultPrompts = false;
inline constexpr bool kDefaultInstant = true;

class Options {
public:
    bool prompts() {
        load();
        return m_prompts;
    }
    bool instant() {
        load();
        return m_instant;
    }

private:
    // After port_init, which puts settings.txt into the environment.
    void load() {
        if (m_loaded) {
            return;
        }
        m_loaded = true;
        m_prompts = flag("SMS_CARD_PROMPTS", kDefaultPrompts);
        m_instant = flag("SMS_INSTANT_SAVES", kDefaultInstant);
    }
    static bool flag(const char* name, bool fallback) {
        const char* v = std::getenv(name);
        if (!v || !*v) {
            return fallback;
        }
        return std::strcmp(v, "0") != 0 && std::strcmp(v, "off") != 0;
    }

    bool m_loaded = false;
    bool m_prompts = kDefaultPrompts;
    bool m_instant = kDefaultInstant;
};

Options g_options;

} // namespace
} // namespace port::card

extern "C" int port_card_prompts(void) {
    return port::card::g_options.prompts() ? 1 : 0;
}

extern "C" int port_instant_saves(void) {
    return port::card::g_options.instant() ? 1 : 0;
}
