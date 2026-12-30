// A picture that changes while the panel is open: an icon that comes and goes, or a sprite that a plugin builds (a
// window, a card). A picture that never changes is Image() in the layout.
//
//   ui::Picture Icon { "Icon", { x, y }, R"(PANEL\Waypoints\terror_zone_icon)", 1 };
//   layout.Add(Icon.Json(false));                   // hidden until Show()
//   Icon.Bind(ui, panel);                           // after every open
//   Icon.Show(ui, true);
//   Card.Set(ui, spriteName, { x, y, 600, 126 });   // another sprite, at another place and size
//
// Set() needs WidgetServiceSetImageSpriteFieldEnd. The SDK cannot change the frame of a picture.
#pragma once

#include "layout.hpp"
#include "ui.hpp"

#include <string>

namespace d2rl_ui {

class Picture {
public:
	// `art` and `frame` are what the layout shows until Set(). A box without a size shows the art at its own size.
	Picture(std::string name, const Box& box, std::string art, int frame = 0);

	auto Json(bool shown = true) const -> std::string;
	void Bind(const Ui& ui, WidgetHandle panel);

	// `sprite` is a name of a layout, for example from card_art::Sprite or Windows::Sprite. False, with a line in the log,
	// if D2R cannot show it.
	auto Set(const Ui& ui, const std::string& sprite, const Box& box) const -> bool;
	void Show(const Ui& ui, bool on) const;

private:
	std::string  name_;
	Box          box_;
	std::string  art_;
	int          frame_;
	WidgetHandle widget_ = NoItem;
};

}
