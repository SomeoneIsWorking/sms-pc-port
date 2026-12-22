#include "disc_choice.h"

#include "gcdisc.h"
#include "sms_product.h"

#include <memory>

namespace sms_setup {
namespace {

constexpr std::size_t kRevisionByte = 7;

std::string region(char code)
{
	switch (code) {
	case 'P':
		return "the European version";
	case 'J':
		return "the Japanese version";
	case 'K':
		return "the Korean version";
	default:
		return "another version";
	}
}

} // namespace

std::string discProblem(const std::filesystem::path& path)
{
	const std::u8string utf8 = path.u8string();
	const std::string name(utf8.begin(), utf8.end());
	const std::unique_ptr<GCDisc, decltype(&gcdisc_close)> disc(gcdisc_open(name.c_str(), 1), gcdisc_close);
	if (!disc)
		return "That file isn't a GameCube disc image this game can read. Use an .iso, .gcm, .ciso or .rvz.";
	const std::string id = gcdisc_game_id(disc.get());
	if (id == SMS_DISC_ID)
		return gcdisc_header(disc.get())[kRevisionByte] == SMS_DISC_REVISION
		           ? std::string()
		           : "That is a later revision of the North American disc. The first one (revision 0) is needed.";
	if (id.compare(0, 3, "GMS") == 0)
		return "That is " + region(id[3]) + " (" + id + "). The North American one (GMSE01) is needed.";
	return "That disc is another game (" + id + "). Super Mario Sunshine, North America (GMSE01), is needed.";
}

} // namespace sms_setup
