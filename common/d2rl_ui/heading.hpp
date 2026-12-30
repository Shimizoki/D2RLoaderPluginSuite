// The title of a section with the divider under it, as in the Options menu. form::Section draws it; use this for a
// section that is not part of a form.
//
//   ui::Heading Levels { "Levels", { x, y, 815, ui::theme::SectionHead }, Text.Ref("ByLevel") };
//
//   Levels.Load(context, resources, PluginId); // once, when the plugin loads
//   layout.Add(Levels.Json());
//   Levels.Bind(ui, panel);                    // after every open
#pragma once

#include "card_art.hpp"
#include "layout.hpp"
#include "theme.hpp"
#include "ui.hpp"

#include <string>
#include <vector>

namespace d2rl_ui {

class Heading {
public:
	// `box` is the head of the section: theme::SectionHead high for a title of one line. `title` can be a string
	// reference. The divider is as wide as the box. A PanelShell seam goes at its middle.
	Heading(std::string name, const Box& box, std::string title);

	void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) { source_ = { context, resources, pluginId }; }
	// The same, for what already has the source of the art.
	void Load(const card_art::Source& source) { source_ = source; }

	auto Parts() const -> std::vector<std::string>; // positions are relative to the box
	auto Json() const -> std::string;               // in a widget of its own
	void Bind(const Ui& ui, WidgetHandle panel);

private:
	auto DividerBox() const -> Box { return { 0, box_.height - theme::SectionHead + theme::DividerY, box_.width, theme::Divider }; }

	std::string      name_;
	Box              box_;
	std::string      title_;
	card_art::Source source_;
	std::string      sprite_; // of the divider, once made
};

}
