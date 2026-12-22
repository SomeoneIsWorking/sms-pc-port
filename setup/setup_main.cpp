// Asks for the player's disc image and writes its path (UTF-8) to the file named by --result.
// Exit status: 0 chosen, 1 dismissed, 2 no window.
#include "disc_choice.h"
#include "port_paths.h"
#include "sms_product.h"

#include "setup_ui/setup_ui.h"

#include <SDL3/SDL.h>

#include <array>
#include <cstdio>
#include <fstream>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <SDL3/SDL_main.h>

namespace {

enum Exit { kChosen = 0, kDismissed = 1, kNoWindow = 2 };

// The system's file dialog: its answer may come on another thread.
class FileDialog {
public:
	void open()
	{
		{
			const std::scoped_lock lock(mutex_);
			if (open_)
				return;
			open_ = true;
		}
		static constexpr std::array<SDL_DialogFileFilter, 2> kFilters {
			{ { "GameCube disc images", "iso;gcm;ciso;rvz" }, { "All files", "*" } }
		};
		SDL_ShowOpenFileDialog(answer, this, nullptr, kFilters.data(), (int)kFilters.size(), nullptr, false);
	}

	std::vector<std::filesystem::path> take()
	{
		const std::scoped_lock lock(mutex_);
		return std::exchange(chosen_, {});
	}

private:
	static void SDLCALL answer(void* self, const char* const* files, int)
	{
		FileDialog& dialog = *static_cast<FileDialog*>(self);
		const std::scoped_lock lock(dialog.mutex_);
		dialog.open_ = false;
		if (!files) {
			std::fprintf(stderr, "[setup] no file dialog: %s\n", SDL_GetError());
			return;
		}
		if (files[0]) {
			const std::string name = files[0];
			dialog.chosen_.emplace_back(std::u8string(name.begin(), name.end()));
		}
	}

	std::mutex mutex_;
	std::vector<std::filesystem::path> chosen_;
	bool open_ = false;
};

setup_ui::Config screen(const std::string& reason)
{
	setup_ui::Config config;
	config.title            = SMS_PRODUCT_NAME;
	config.message          = reason.empty() ? "Choose your own copy of Super Mario Sunshine to start playing." : reason;
	config.hint             = ".iso, .gcm, .ciso or .rvz of the " SMS_DISC_EDITION " disc (" SMS_DISC_ID ")\n"
	                          "CRC32 of the full .iso or .gcm: " SMS_DISC_CRC32;
	config.footer           = "The disc image is only read, where it is. You are asked once.";
	config.files            = { { "disc", "", "Super Mario Sunshine disc image" } };
	config.placement        = setup_ui::Placement::Adopt;
	config.browse_label     = "Choose disc image";
	config.again_label      = "Choose another file";
	config.accepted_message = "Starting the game.";
	return config;
}

// The packages' own font (tools/release), else one of the system's.
setup_ui::ViewOptions viewOptions()
{
	setup_ui::ViewOptions options;
	options.window_title   = SMS_PRODUCT_NAME;
	const std::string font = port_paths::programDir() + "/DejaVuSans.ttf";
	if (std::ifstream(font, std::ios::binary))
		options.font_path = font;
	return options;
}

std::optional<std::filesystem::path> ask(const std::string& reason, bool& opened)
{
	std::optional<std::filesystem::path> accepted;
	setup_ui::Session session(screen(reason), {}, [&](const std::vector<setup_ui::StagedFile>& files) {
		const std::string problem = sms_setup::discProblem(files.front().path);
		if (problem.empty())
			accepted = files.front().path;
		return problem;
	});
	setup_ui::View view(session, viewOptions());
	opened = view.open();
	if (!opened) {
		std::fprintf(stderr, "[setup] no window: %s\n", view.last_error().c_str());
		return std::nullopt;
	}
	FileDialog dialog;
	while (view.running()) {
		for (const setup_ui::Request& request : view.poll()) {
			if (request.kind == setup_ui::RequestKind::Browse)
				dialog.open();
			else if (request.kind == setup_ui::RequestKind::Cancel)
				view.finish();
		}
		if (const auto chosen = dialog.take(); !chosen.empty()) {
			std::string error;
			session.add_selected(chosen, error);
		}
		session.validate_if_ready();
		view.frame();
		if (session.status() == setup_ui::Status::Accepted)
			view.finish();
	}
	view.close();
	return accepted;
}

bool savePicture(const std::string& reason, const std::string& file)
{
	setup_ui::Session session(screen(reason), {}, [](const auto&) { return std::string(); });
	setup_ui::ViewOptions options = viewOptions();
	options.offscreen             = true;
	setup_ui::View view(session, options);
	std::vector<std::uint32_t> pixels;
	int width = 0, height = 0;
	if (!view.open() || !view.capture(pixels, width, height))
		return false;
	SDL_Surface* picture = SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_ARGB8888, pixels.data(), width * 4);
	const bool saved     = picture && SDL_SaveBMP(picture, file.c_str());
	SDL_DestroySurface(picture);
	return saved;
}

} // namespace

int main(int argc, char** argv)
{
	std::string result, reason, check, shot;
	for (int i = 1; i + 1 < argc; i += 2) {
		const std::string option = argv[i];
		if (option == "--result")
			result = argv[i + 1];
		else if (option == "--reason")
			reason = argv[i + 1];
		else if (option == "--check")
			check = argv[i + 1];
		else if (option == "--shot")
			shot = argv[i + 1];
	}
	if (!check.empty()) {
		const std::string problem = sms_setup::discProblem(std::u8string(check.begin(), check.end()));
		std::printf("%s\n", problem.empty() ? "ok" : problem.c_str());
		return problem.empty() ? kChosen : kDismissed;
	}
	if (!shot.empty())
		return savePicture(reason, shot) ? kChosen : kNoWindow;
	if (result.empty()) {
		std::printf("usage: sms-setup [--reason TEXT] (--result FILE | --shot FILE.bmp) | --check DISC\n"
		            "Asks for the Super Mario Sunshine disc image and writes its path to FILE;\n"
		            "--shot draws the window into a picture without showing it;\n"
		            "--check says whether the game can be played from DISC.\n");
		return kChosen;
	}
	bool opened       = false;
	const auto chosen = ask(reason, opened);
	if (!opened)
		return kNoWindow;
	if (!chosen)
		return kDismissed;
	const std::u8string path = chosen->u8string();
	std::ofstream out(std::filesystem::path(std::u8string(result.begin(), result.end())), std::ios::binary);
	out.write(reinterpret_cast<const char*>(path.data()), (std::streamsize)path.size());
	return out.good() ? kChosen : kNoWindow;
}
