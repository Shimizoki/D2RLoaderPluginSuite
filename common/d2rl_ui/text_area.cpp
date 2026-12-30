#include "text_area.hpp"

#include "card_art.hpp"
#include "dropdown.hpp"
#include "game_art.hpp"
#include "input_art.hpp"
#include "theme.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <utility>

namespace d2rl_ui {

namespace {

constexpr int   PadX = 32, PadTop = 18, PadBottom = 30; // the letters that hang need room below the last line
constexpr int   LineHeight  = 38;
constexpr int   CursorWidth = 3;
constexpr float Points      = 26; // $MediumFontSize
// The drawn text with $ReducedSpacing is this much wider than its letters alone, as measured on the screen.
constexpr float Spread = 1.013F;

constexpr char Style[] = R"({"fontFace":"BlizzardGlobal","fontColor":"$FontColorWhite","pointSize":"$MediumFontSize","spacing":"$ReducedSpacing","alignment":{"h":"left","v":"center"}})";
// The placeholder of the Chronicle search.
constexpr char HintStyle[] = R"({"fontFace":"BlizzardGlobal","fontColor":{"r":255,"g":255,"b":255,"a":84},"pointSize":"$MediumFontSize","spacing":"$ReducedSpacing","alignment":{"h":"left","v":"center"}})";

auto Now() -> uint64_t { return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count()); }

auto Down(int key) -> bool { return (GetAsyncKeyState(key) & 0x8000) != 0; }

auto Inside(const D2RL::Widgets::ScreenRect& box, const D2RL::Widgets::Point& point) -> bool {
	return point.x >= box.x && point.x < box.x + box.width && point.y >= box.y && point.y < box.y + box.height;
}

auto ListBox(const Box& box) -> Box { return { box.x + PadX, box.y + PadTop, box.width - PadX - 12, (box.height - PadTop - PadBottom) / LineHeight * LineHeight }; }

}

TextArea::TextArea(std::string id, const Box& box, std::string placeholder, size_t maxCharacters)
    : id_(std::move(id)), placeholder_(std::move(placeholder)), box_(box), list_(id_ + "Lines", ListBox(box), { .rowHeight = LineHeight, .gap = 0, .wheelRows = 3 }),
      model_(
          [this](char32_t code) {
	          const float em = font_.Loaded() ? font_.Width(EncodeUtf8(std::u32string_view(&code, 1))) : 0.55F;
	          return em * Points * theme::UnitsPerPoint * Spread;
          },
          static_cast<float>(ListBox(box).width - List::Gutter - scroll::Width - 2 * CursorWidth), maxCharacters) {
	list_.SetFill([this](int slot, int line) { Fill(slot, line); });
}

void TextArea::Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const D2RL::InputService* input, const char* pluginId) {
	context_   = context;
	resources_ = resources;
	pluginId_  = pluginId;
	if (D2RL::HasInputServiceField(input, D2RL::InputServiceEndTextSessionFieldEnd)) {
		input_     = input;
		clipboard_ = D2RL::HasInputServiceField(input, D2RL::InputServiceSetClipboardTextFieldEnd);
	} else {
		context->LogWarn("Text boxes need a newer D2RLoader: they take no typing.");
	}
}

auto TextArea::Json() const -> std::string {
	const Box lines = ListBox(box_);
	std::vector<std::string> parts {
		Image(id_ + "Frame", { box_.x, box_.y }, R"(PANEL\Loot_Filter\LootFilter_InputSlot)", 0, false),
		Element("TextBoxWidget", id_ + "Hint", Fields(Box { lines.x, lines.y, lines.width - scroll::Width, LineHeight }).Text("text", placeholder_).Raw("style", HintStyle)),
		list_.Json([this](int slot, const Box& row) -> std::vector<std::string> {
			Fields text(Box { 0, 0, row.width, row.height });
			text.Text("text", "").Raw("style", Style);
			return { Element("RectangleWidget", Name("Selection", slot), Fields(Box { 0, 0, 1, row.height }).Raw("color", "[1,1,1,0.25]").Bool("visible", false)),
				Element("TextBoxWidget", Name("Text", slot), text),
				Element("RectangleWidget", Name("Cursor", slot), Fields(Box { 0, 4, CursorWidth, row.height - 8 }).Raw("color", "[0.85,0.85,0.85,0.9]").Bool("visible", false)) };
		}),
		Element("RectangleWidget", id_ + "Shade", Fields(box_).Raw("color", "[0,0,0,0.55]").Bool("visible", false)),
	};
	return Join(parts);
}

void TextArea::Bind(const Ui& ui, WidgetHandle panel) {
	Stop();
	ui_       = ui;
	enabled_  = true;
	dragging_ = false;
	starting_ = 0;
	refusal_  = D2RL::Input::Result::Success;
	if (!font_.Loaded()) {
		font_ = FontMetrics(game_art::ReadFile(context_, resources_, "data/hd/ui/fonts/blizzardglobal-v5_81.ttf"));
		if (!font_.Loaded()) context_->LogWarn("Text boxes: could not read the BlizzardGlobal font.");
		model_.Set(model_.Text()); // wrap it again, with the right widths
	}

	frame_ = ui.Find(panel, id_ + "Frame");
	if (sprite_.empty()) sprite_ = card_art::Sprite({ context_, resources_, pluginId_.c_str() }, input_art::CodeField, 0, box_.width, box_.height);
	const D2RL::Widgets::Rect rect { box_.x, box_.y, box_.width, box_.height };
	if (sprite_.empty() || ui.widgets->setImageSprite(ui.context, frame_, sprite_.c_str(), &rect) != Ok || ui.widgets->setWidgetVisible(ui.context, frame_, true) != Ok) {
		ui.context->LogWarn(("Text boxes: could not show the frame of " + id_).c_str());
	}

	rows_.clear();
	for (int slot = 0; slot < list_.Slots(); ++slot) {
		rows_.push_back({ ui.Find(panel, Name("Text", slot)), ui.Find(panel, Name("Selection", slot)), ui.Find(panel, Name("Cursor", slot)) });
	}
	shade_ = ui.Find(panel, id_ + "Shade");
	(void)ui.widgets->setWidgetVisible(ui.context, shade_, false);
	hint_ = ui.Find(panel, id_ + "Hint");
	changed_ = false;
	list_.Bind(ui, panel);
	list_.ScrollToTop(ui);
	Draw(ui, false);
}

void TextArea::SetText(const Ui& ui, std::string_view text) {
	model_.Set(text);
	Draw(ui, true);
}

void TextArea::SetEnabled(const Ui& ui, bool on) {
	enabled_ = on;
	if (!on) Stop();
	(void)ui.widgets->setWidgetVisible(ui.context, shade_, !on);
}

void TextArea::Fill(int slot, int line) {
	if (slot >= static_cast<int>(rows_.size()) || line >= static_cast<int>(model_.Lines())) return;
	const Row&   row   = rows_[static_cast<size_t>(slot)];
	const auto   index = static_cast<size_t>(line);
	const auto&  span  = model_.LineAt(index);
	(void)ui_.widgets->setText(ui_.context, row.text, model_.LineText(index).c_str());

	const size_t from = std::max(model_.SelectionBegin(), span.begin), to = std::min(model_.SelectionEnd(), span.end);
	// A selection that goes on over the line break shows a little past the end.
	const bool  over     = model_.Selected() && model_.SelectionBegin() <= span.end && model_.SelectionEnd() > span.end;
	const bool  selected = model_.Selected() && (from < to || over);
	if (selected) {
		const float               x = model_.Width(index, from), end = model_.Width(index, std::max(from, to)) + (over ? 10.0F : 0.0F);
		const D2RL::Widgets::Rect rect { Units(x), 0, std::max(1, Units(end - x)), LineHeight };
		(void)ui_.widgets->setWidgetRect(ui_.context, row.selection, &rect);
	}
	(void)ui_.widgets->setWidgetVisible(ui_.context, row.selection, selected);

	const bool here = Typing() && index == model_.CursorLine();
	if (here) {
		const D2RL::Widgets::Rect rect { Units(model_.Width(index, model_.Cursor())), 4, CursorWidth, LineHeight - 8 };
		(void)ui_.widgets->setWidgetRect(ui_.context, row.cursor, &rect);
	}
	(void)ui_.widgets->setWidgetVisible(ui_.context, row.cursor, here);
}

void TextArea::Draw(const Ui& ui, bool follow) {
	dirty_ = false;
	blink_ = Now();
	list_.SetCount(ui, static_cast<int>(model_.Lines()));
	if (follow) list_.EnsureVisible(ui, static_cast<int>(model_.CursorLine()));
	// The text of the placeholder is in the layout, where it can be a key of the strings.
	(void)ui.widgets->setWidgetVisible(ui.context, hint_, model_.Empty());
}

void TextArea::Blink(const Ui& ui) {
	const int slot = static_cast<int>(model_.CursorLine()) - list_.First();
	if (!Typing() || slot < 0 || slot >= static_cast<int>(rows_.size())) return;
	(void)ui.widgets->setWidgetVisible(ui.context, rows_[static_cast<size_t>(slot)].cursor, (Now() - blink_) / 530 % 2 == 0);
}

auto TextArea::Under(const Ui& ui, const D2RL::Widgets::Point& point, size_t& line, float& x) const -> bool {
	D2RL::Widgets::ScreenRect first {};
	if (rows_.empty() || ui.widgets->getWidgetScreenRect(ui.context, rows_.front().text, &first) != Ok || first.width <= 0 || first.height <= 0) return false;
	const float unit = static_cast<float>(first.height) / LineHeight;
	const int   slot = static_cast<int>((point.y - first.y + first.height) / first.height) - 1; // rounds down, also above the box
	const int   at   = std::clamp(list_.First() + slot, 0, static_cast<int>(model_.Lines()) - 1);
	line             = static_cast<size_t>(at);
	x                = (point.x - first.x) / unit;
	return true;
}

void TextArea::Frame(const Ui& ui, const Mouse& pointer) {
	// A press on an open dropdown list is not for this box. The game can have closed the list when the press is seen.
	const bool open  = Dropdown::OpenList(ui) != NoItem;
	Mouse      mouse = pointer;
	if (open || covered_) mouse.Swallow();
	covered_ = open;

	(void)list_.Frame(ui, mouse); // a drag of the scrollbar

	const auto                point = mouse.Position(ui);
	D2RL::Widgets::ScreenRect frame {};
	const bool                known  = point && ui.widgets->getWidgetScreenRect(ui.context, frame_, &frame) == Ok;
	const bool                inside = known && Inside(frame, *point);
	if (mouse.Pressed() && known) {
		if (inside && enabled_) {
			// One of the game's inputs can have the keyboard, and then there is no session.
			if (D2RL::HasWidgetServiceField(ui.widgets, D2RL::WidgetServiceClearFocusFieldEnd) && !Typing()) (void)ui.widgets->clearFocus(ui.context);
			starting_ = 30;
			size_t line = 0;
			float  x    = 0;
			// The scrollbar is at the right end of the box, and a press on it is not a place in the text.
			const float unit = static_cast<float>(frame.width) / static_cast<float>(box_.width);
			if (point->x < frame.x + frame.width - (scroll::Width + 14) * unit && Under(ui, *point, line, x)) {
				const size_t at     = model_.At(line, x);
				const bool   twice  = Now() - clicked_ < 400 && at == clickAt_;
				model_.Place(at, Down(VK_SHIFT));
				if (twice) model_.SelectWord();
				clicked_  = Now();
				clickAt_  = at;
				dragging_ = !twice;
				Draw(ui, true);
			}
		} else {
			starting_ = 0;
			if (Typing()) {
				Stop();
				Draw(ui, false);
			}
		}
	}
	if (!mouse.Down()) dragging_ = false;
	if (dragging_ && point) {
		size_t line = 0;
		float  x    = 0;
		if (Under(ui, *point, line, x)) {
			const size_t at = model_.At(line, x);
			if (at != model_.Cursor()) {
				model_.Place(at, true);
				Draw(ui, true);
			}
		}
	}

	// The game may still hold the keyboard for one of its own inputs for a moment after the click.
	if (starting_ > 0) {
		--starting_;
		Start();
		if (Typing()) {
			starting_ = 0;
			Draw(ui, false);
		}
	}
	Shortcuts();
	if (dirty_) Draw(ui, true);
	Blink(ui);
}

auto TextArea::OnCommand(const Ui& ui, std::string_view command) -> bool { return list_.OnCommand(ui, command); }

void TextArea::Closed() {
	starting_ = 0;
	Stop();
	list_.Closed();
}

void TextArea::Start() {
	if (Typing() || input_ == nullptr) return;
	const D2RL::Input::TextSessionRegistration registration {
		.structSize = D2RL::Input::TextSessionRegistrationSize,
		.callback   = OnText,
		.userData   = this,
	};
	refusal_ = input_->beginTextSession(context_, &registration, &session_);
	if (refusal_ != D2RL::Input::Result::Success) session_ = D2RL::Input::InvalidTextSessionHandle;
	// Keys that are already down are not new shortcuts.
	held_ = ~0U;
}

void TextArea::Stop() {
	if (!Typing()) return;
	(void)input_->endTextSession(context_, session_);
	session_ = D2RL::Input::InvalidTextSessionHandle;
}

void __cdecl TextArea::OnText(const D2RL::PluginContext*, const D2RL::Input::TextEvent* event, void* self) noexcept {
	using Kind = D2RL::Input::TextEventKind;
	auto& area = *static_cast<TextArea*>(self);
	if (event == nullptr) return;
	if (event->kind == Kind::Ended) {
		area.session_ = D2RL::Input::InvalidTextSessionHandle;
		area.dirty_   = true;
		return;
	}
	try {
		// Never keep the keyboard without the text on the screen.
		D2RL::Widgets::State state {};
		if (area.ui_.widgets->getWidgetState(area.ui_.context, area.frame_, &state) != Ok) return area.Stop();
		if (event->kind == Kind::Character) {
			// Ctrl with a letter is a shortcut, and Ctrl with Alt is AltGr, which types.
			const bool control = (event->modifiers & 0x0CU) != 0, alt = (event->modifiers & 0x30U) != 0;
			if (control && !alt) return;
			area.model_.Type(static_cast<char32_t>(event->codePoint));
			area.changed_ = true;
		} else if (event->kind == Kind::EditKey) {
			area.Key(*event);
		} else {
			return;
		}
		area.dirty_ = true; // drawn in the next update
	} catch (...) {
	}
}

void TextArea::Key(const D2RL::Input::TextEvent& event) {
	const bool shift = (event.modifiers & 0x03U) != 0, control = (event.modifiers & 0x0CU) != 0;
	switch (event.virtualKey) {
	case VK_BACK: model_.Backspace(control); changed_ = true; break;
	case VK_DELETE: model_.Delete(control); changed_ = true; break;
	case VK_RETURN: model_.NewLine(); changed_ = true; break;
	case VK_LEFT: model_.Left(shift, control); break;
	case VK_RIGHT: model_.Right(shift, control); break;
	case VK_UP: model_.Up(shift); break;
	case VK_DOWN: model_.Down(shift); break;
	case VK_HOME: model_.Home(shift, control); break;
	case VK_END: model_.End(shift, control); break;
	case VK_ESCAPE:
		Stop();
		if (escape_) escape_();
		break;
	default: break;
	}
}

void TextArea::Copy() {
	if (model_.Selected()) (void)input_->setClipboardText(context_, model_.SelectedText().c_str());
}

// The session gives no letters with Ctrl, so these are read as the mouse is: only while this box has the keyboard.
void TextArea::Shortcuts() {
	if (!Typing()) return;
	const bool control = Down(VK_CONTROL) && !Down(VK_MENU);
	constexpr int Keys[] { 'A', 'C', 'X', 'V' };
	uint32_t      now = 0;
	for (size_t i = 0; i < std::size(Keys); ++i) {
		if (Down(Keys[i])) now |= 1U << i;
	}
	const uint32_t pressed = now & ~held_;
	held_                  = now;
	if (!control || pressed == 0) return;
	if (pressed & 1U) model_.SelectAll();
	if (clipboard_ && (pressed & 2U)) Copy();
	if (clipboard_ && (pressed & 4U)) {
		Copy();
		model_.DeleteSelection();
		changed_ = true;
	}
	if (clipboard_ && (pressed & 8U)) {
		uint32_t size = 0;
		(void)input_->getClipboardText(context_, nullptr, 0, &size);
		if (size > 0 && size < 1'048'576) {
			std::string text(size + 1, '\0');
			if (input_->getClipboardText(context_, text.data(), static_cast<uint32_t>(text.size()), &size) == D2RL::Input::Result::Success) {
				model_.Paste(std::string_view(text.c_str()));
				changed_ = true;
			}
		}
	}
	dirty_ = true;
}

}
