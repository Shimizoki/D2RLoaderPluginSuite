// The list art of the game behind a row, cut to width: D2R scales a picture by its width, which would make it lower.
#pragma once

#include "card_build.hpp"
#include "layout.hpp"
#include "ui.hpp"

#include <string>

namespace d2rl_ui::card_art {

// Of the Loot Filter rule list. It is theme::CardHeight high.
inline constexpr const char* ListItem = "data/hd/global/ui/panel/loot_filter/slot_large_list.sprite";

// What is needed to read and register art.
struct Source {
	const D2RL::PluginContext*   context   = nullptr;
	const D2RL::ResourceService* resources = nullptr;
	const char*                  pluginId  = nullptr;
};

// Shows `file` in the image widget `widget` of the panel, `place` wide. The height of the picture must be that of the
// place. `sprite` keeps the built picture: it is empty until the first call, which builds it.
void Show(const Ui& ui, WidgetHandle panel, const Source& source, const std::string& widget, const char* file, const Box& place, const std::string& name, std::string& sprite);

// The registered sprite of one frame of an art at a size (card_build.hpp), for setImageSprite. Built on first use. Empty,
// with a line in the log, if the art cannot be read or has no such frame.
auto Sprite(const Source& source, const card::Art& art, int frame, int width, int height, const card::Options& options = {}) -> std::string;

// How many frames an art has. 0 if it cannot be read.
auto Frames(const Source& source, const card::Art& art) -> int;

}
