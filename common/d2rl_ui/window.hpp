// Windows of any size in the look of the game, as sprites for a layout. The art is read from the player's own game
// files at run time; a plugin ships none of it. The game opens its archives after the plugins load, so the art is read
// on first use, not in Load.
//
//   d2rl_ui::Windows windows;                                // or windows { d2rl_ui::frames::ModalNoTitle }
//   windows.Load(context, resources, PluginId);            // once, when the plugin loads
//   const std::string name = windows.Sprite(800, 600, 1);  // the "filename" of an ImageWidget of 800 x 600
//   const int slots[] { 400 };                             // or with a button slot around x = 400 in the top edge
//   const std::string slotted = windows.Sprite(800, 600, 1, slots);
//
// D2R keeps a sprite by its path, so the name of a window tells its size, seed and slots.
#pragma once

#include <d2rl_ui/frame.hpp>

#include <D2RLPlugin/api.h>

#include <map>
#include <span>
#include <string>

namespace d2rl_ui {

class Windows {
public:
	// One for each kind of frame (frame_style.hpp).
	explicit Windows(const FrameStyle& style = frames::ModalXl) : art_(style) {}

	// Call when the plugin loads. False with a line in the log if this D2RLoader cannot read game files.
	auto Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) -> bool;

	// Reads and takes apart the game's art, once. False with a line in the log if that is not possible, which is always so
	// while the plugins load. Sprite calls it, so call it yourself only to choose when the time is spent.
	auto Ready() -> bool;

	// The name for a layout of the window of this size, seed and top slots (FrameArt::Build), made on first use. Empty,
	// with a line in the log, if it cannot be made. D2RLoader removes the sprites when the plugin unloads.
	auto Sprite(int width, int height, uint32_t seed, std::span<const int> slots = {}) -> std::string;

	// For the style and the places where slots fit.
	auto Art() const -> const FrameArt& { return art_; }

private:
	const D2RL::PluginContext*             context_   = nullptr;
	const D2RL::ResourceService*           resources_ = nullptr;
	std::string                            id_;
	FrameArt                               art_;
	std::map<std::string, std::string>     made_; // file name to layout name
};

}
