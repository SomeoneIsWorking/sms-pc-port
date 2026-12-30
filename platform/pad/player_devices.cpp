#include "player_devices.h"

#include <lucent/player_devices.h>

#include <cstdlib>
#include <optional>
#include <string>

using lucent::player_devices::Kind;

namespace {

constexpr const char* kKeyboard = "keyboard";
constexpr std::size_t kPlayers  = 2;

} // namespace

struct PlayerDevices::Seats {
	lucent::player_devices::Seats all { kPlayers };

	[[nodiscard]] int controller_of(std::size_t player, bool unpluggedToo) const
	{
		for (const auto& seated : all.devices()) {
			if (seated.player == player && seated.device.kind == Kind::gamepad && (seated.connected || unpluggedToo)) {
				return std::atoi(seated.device.id.c_str());
			}
		}
		return kNone;
	}
};

PlayerDevices::PlayerDevices()
    : seats_(std::make_unique<Seats>())
    , keyboard_(false)
{
}
PlayerDevices::~PlayerDevices() = default;

void PlayerDevices::arrived(int id) { seats_->all.arrived({ .id = std::to_string(id), .kind = Kind::gamepad, .lasting = false }); }
void PlayerDevices::left(int id) { seats_->all.left(std::to_string(id)); }

void PlayerDevices::use_keyboard()
{
	keyboard_ = true;
	seats_->all.arrived({ .id = kKeyboard, .kind = Kind::keyboard });
	seats_->all.assign(kKeyboard, 0);
}

int PlayerDevices::first() const { return seats_->controller_of(0, false); }
int PlayerDevices::second() const { return seats_->controller_of(1, true); }

bool PlayerDevices::give(int id, int player)
{
	return seats_->all.assign(std::to_string(id), player < 0 ? std::nullopt : std::optional<std::size_t>(player));
}
