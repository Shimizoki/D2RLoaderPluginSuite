// Windows of any size in the look of the game, as sprites for a layout. The art is read from the player's own game
// files at run time; a plugin ships none of it. The game opens its archives after the plugins load, so the art is not
// read in Load. WindowImage and ArtPiece make theirs when the client has started (the title screen), and on first use if
// that did not work. Windows alone reads on first use.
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
#include <d2rl_ui/layout.hpp>
#include <d2rl_ui/ui.hpp>

#include <D2RLPlugin/api.h>

#include <map>
#include <span>
#include <string>
#include <vector>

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

// Where a CloseButton or SquareButton goes so that it sits in the slot of `window` around `middle`, from its left side.
// That is the x of a top slot, or for a corner slot mount.x from either side.
auto SlotButton(const Box& window, const FrameStyle& style, int middle) -> Position;

// The window behind a panel, as a control. It is the game's titled modal, stretched, until the built one replaces it on
// the first open. It needs WidgetServiceSetImageSpriteFieldEnd. It must not move after Load.
class WindowImage {
public:
	WindowImage(std::string name, const Box& box, const FrameStyle& style, uint32_t seed, std::vector<int> slots = {});

	auto Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) -> bool;
	auto Json() const -> std::string;
	void Bind(const Ui& ui, WidgetHandle panel); // call this after every open

private:
	auto Make() -> std::string; // the sprite of this window, built once

	std::string      name_;
	Box              box_;
	uint32_t         seed_;
	std::vector<int> slots_;
	Windows          windows_;
};

// A rectangle cut out of one of the game's pictures at run time, to use a part of a frame on a different one. `box` is
// where it goes and how large it is, and `left` and `top` are its place in the picture. It is hidden until Bind() has
// made it, and stays so if that is not possible. It needs WidgetServiceSetImageSpriteFieldEnd. It must not move after
// Load.
class ArtPiece {
public:
	ArtPiece(std::string name, const Box& box, const char* art, int left, int top) : name_(std::move(name)), box_(box), art_(art), left_(left), top_(top) {}

	void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId);
	auto Json() const -> std::string;
	void Bind(const Ui& ui, WidgetHandle panel); // call this after every open

private:
	auto Make() -> bool; // cuts and registers the piece, once

	const D2RL::PluginContext*   context_   = nullptr;
	const D2RL::ResourceService* resources_ = nullptr;
	std::string                  id_;
	std::string                  name_;
	Box                          box_;
	const char*                  art_; // the game file
	int                          left_, top_;
	std::string                  sprite_; // the name for a layout, once made
};

}
