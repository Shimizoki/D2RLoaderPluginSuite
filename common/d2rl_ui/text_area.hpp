// A text box of several lines that the plugin draws itself (design/text-box): a cursor, a selection, the clipboard,
// scrolling, and the keyboard through a text session.
//
//   ui::TextArea Names { "Names", { x, y, 1310, 340 }, "Monster names, separated by commas" };
//   Names.Load(context, resources, input, pluginId); // once
//   Scrolling.Add(Names.Lines());                    // for the mouse wheel; the panel needs a WheelSurface
//   layout.Add(Names.Json());
//
// Call Bind after every open, Frame in every UI update while the panel is open, OnCommand for its clicks (the arrows of
// the scrollbar), and Closed when the panel closes. Closed gives the keyboard back, so it must not be left out.
#pragma once

#include "font_metrics.hpp"
#include "list.hpp"
#include "mouse.hpp"
#include "text_model.hpp"
#include "ui.hpp"

#include <D2RLPlugin/api.h>

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace d2rl_ui {

class TextArea {
public:
	TextArea(std::string id, const Box& box, std::string placeholder = {}, size_t maxCharacters = 4000);
	TextArea(const TextArea&)            = delete; // the text session keeps a pointer to it
	TextArea& operator=(const TextArea&) = delete;

	void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const D2RL::InputService* input, const char* pluginId);

	auto Json() const -> std::string;
	void Bind(const Ui& ui, WidgetHandle panel);
	void Frame(const Ui& ui, const Mouse& mouse);
	auto OnCommand(const Ui& ui, std::string_view command) -> bool;
	void Closed();

	void SetText(const Ui& ui, std::string_view text);
	auto Text() const -> std::string { return model_.Text(); }
	// Takes the keyboard without a click, as when a view opens for this box.
	void Focus() { starting_ = 30; }
	// True once after the player changed the text.
	auto TakeChanged() -> bool { return std::exchange(changed_, false); }
	// Escape leaves the box, and then calls this.
	void OnEscape(std::function<void()> escape) { escape_ = std::move(escape); }
	void SetEnabled(const Ui& ui, bool on);
	auto Typing() const -> bool { return session_ != D2RL::Input::InvalidTextSessionHandle; }
	// The last refusal of the keyboard, for a spike. Success while none.
	auto Refusal() const -> D2RL::Input::Result { return refusal_; }
	auto Lines() -> List& { return list_; }

private:
	static void __cdecl OnText(const D2RL::PluginContext* context, const D2RL::Input::TextEvent* event, void* self) noexcept;

	void Start();
	void Stop();
	void Key(const D2RL::Input::TextEvent& event);
	void Shortcuts();
	void Copy();
	void Fill(int slot, int line);
	// Shows the text again. With `follow` the list scrolls to the cursor.
	void Draw(const Ui& ui, bool follow);
	void Blink(const Ui& ui);
	auto Name(const char* part, int slot) const -> std::string { return id_ + part + std::to_string(slot); }
	auto Units(float width) const -> int { return static_cast<int>(width + 0.5F); }
	// The line and the place across it under a point of the screen.
	auto Under(const Ui& ui, const D2RL::Widgets::Point& point, size_t& line, float& x) const -> bool;

	std::string id_, placeholder_;
	Box         box_;
	List        list_;
	FontMetrics font_;
	TextModel   model_;

	const D2RL::PluginContext*   context_   = nullptr;
	const D2RL::ResourceService* resources_ = nullptr;
	const D2RL::InputService*    input_     = nullptr;
	std::string                  pluginId_;
	std::string                  sprite_; // of the frame

	struct Row {
		WidgetHandle text = NoItem, selection = NoItem, cursor = NoItem;
	};
	std::vector<Row> rows_;
	Ui               ui_;
	WidgetHandle     hint_  = NoItem;
	WidgetHandle     frame_ = NoItem;
	WidgetHandle     shade_ = NoItem;

	D2RL::Input::TextSessionHandle session_ = D2RL::Input::InvalidTextSessionHandle;
	D2RL::Input::Result            refusal_ = D2RL::Input::Result::Success;
	std::function<void()>          escape_;
	bool                           clipboard_ = false; // D2RLoader has it
	bool                           changed_   = false;

	bool     enabled_  = true;
	bool     dirty_    = false; // the text or the cursor changed
	bool     dragging_ = false;
	bool     covered_  = false; // a dropdown list was open in the last update
	int      starting_ = 0;     // updates left to try for the keyboard
	uint32_t held_     = 0;     // the shortcut keys that are down
	uint64_t blink_    = 0;     // when the cursor was last moved
	uint64_t clicked_  = 0;     // when the last click was
	size_t   clickAt_  = 0;
};

}
