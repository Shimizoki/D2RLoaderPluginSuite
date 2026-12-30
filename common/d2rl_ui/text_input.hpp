// A text box of one line (design/text-box): the game's own input in a frame made from the game's art. It has the game's
// cursor, selection, clipboard and input method.
//
//   ui::TextInput Search { "Search", { x, y, 800, ui::TextInput::Height }, Text.Ref("SearchHint"), 80 };
//   Search.Load(context, resources, pluginId); // once
//   layout.Add(Search.Json());
//
// Call Bind after every open and Frame in every UI update while the panel is open. The panel needs
// PanelView.textEntry, or the game gets the keys too.
#pragma once

#include "layout.hpp"
#include "mouse.hpp"
#include "ui.hpp"

#include <D2RLPlugin/api.h>

#include <string>
#include <string_view>

namespace d2rl_ui {

class TextInput {
public:
	static constexpr int Height = 88;

	// The box is Height high. The placeholder can be a key of the strings.
	TextInput(std::string id, const Box& box, std::string placeholder = {}, int maxLength = 120);

	void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId);

	auto Json() const -> std::string;
	void Bind(const Ui& ui, WidgetHandle panel);

	// Gives and takes the keyboard on clicks, and reads the text. True if the text changed.
	auto Frame(const Ui& ui, const Mouse& mouse) -> bool;

	auto Value() const -> const std::string& { return value_; }
	void SetValue(const Ui& ui, std::string_view value);
	void SetEnabled(const Ui& ui, bool on);

private:
	void ShowHint(const Ui& ui) const;

	std::string id_, placeholder_, value_;
	Box         box_;
	int         maxLength_;

	const D2RL::PluginContext*   context_   = nullptr;
	const D2RL::ResourceService* resources_ = nullptr;
	std::string                  pluginId_;
	std::string                  sprite_; // of the frame

	WidgetHandle input_ = NoItem, frame_ = NoItem, hint_ = NoItem, shade_ = NoItem;
	bool         enabled_ = true;
	bool         covered_ = false; // a dropdown list was open in the last update
};

}
