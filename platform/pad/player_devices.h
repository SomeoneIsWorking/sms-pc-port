// Which controller plays for which of the two players on one machine. The places are kept by Lucent's
// player_devices; pad.cpp says what joins, leaves and takes over.
#ifndef PAD_PLAYER_DEVICES_H
#define PAD_PLAYER_DEVICES_H

#include <memory>

class PlayerDevices {
public:
	static const int kNone = -1000; // no controller (a controller's id is pad.cpp's)

	PlayerDevices();
	~PlayerDevices();

	void arrived(int id);
	void left(int id); // its place is kept until give() gives it to another
	void use_keyboard();
	bool keyboard_used() const { return keyboard_; }

	// The first player's controller, kNone while they have none plugged in.
	int first() const;
	// The second player's, plugged in or not.
	int second() const;
	// Gives a controller to player 0 or 1, or to nobody (-1). The one it takes the place of goes where
	// this one came from. False if it would leave the first player without a device.
	bool give(int id, int player);

private:
	struct Seats;
	std::unique_ptr<Seats> seats_;
	bool keyboard_;
};

#endif
