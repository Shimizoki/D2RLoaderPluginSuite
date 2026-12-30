#include "guide.hpp"

#include "snippet.hpp"

#include <d2rl_ui/dropdown.hpp>
#include <d2rl_ui/list.hpp>
#include <d2rl_ui/scroll_area.hpp>

#include <windows.h>

namespace d2rlui {

namespace {

constexpr ui::Box View { -1420, -950, 2840, 1840 }; // above the Back button
constexpr int     LineHeight  = 40;
constexpr int     Indent      = 56; // of one tab of code
constexpr int     CodePadding = 20;
constexpr int     BlockGap    = 36;
constexpr int     ParamName   = 560;
constexpr int     EndSpace    = 620; // so that a dropdown at the end has room for its list

constexpr ui::Color CodeBack { 0.10F, 0.11F, 0.13F, 0.95F };
constexpr ui::Color Line { 0.45F, 0.36F, 0.18F, 0.9F };

constexpr ui::TextStyle Heading { "$FontColorGoldYellow", "$LargeFontSize", "left" };
constexpr ui::TextStyle Caption { "$FontColorGoldYellow", "$MediumFontSize", "left" };
constexpr ui::TextStyle Prose { "$FontColorLightGold", "$SmallFontSize", "left" };
// The face of the game's text boxes. It has small letters, which the usual face draws as small capitals.
constexpr ui::TextStyle Source { "$FontColorWhite", "$SmallFontSize", "left", false, "BlizzardGlobal", 24 };
constexpr ui::TextStyle Name { "$FontColorGoldYellow", "$SmallFontSize", "left", false, "BlizzardGlobal", 24 };

// An RCDATA resource of this DLL.
auto Resource(const wchar_t* name) -> std::string_view {
	static const char here   = 0;
	HMODULE           module = nullptr;
	if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&here), &module)) return {};
	const HRSRC found = FindResourceW(module, name, reinterpret_cast<LPCWSTR>(RT_RCDATA));
	if (found == nullptr) return {};
	const HGLOBAL loaded = LoadResource(module, found);
	if (loaded == nullptr) return {};
	return { static_cast<const char*>(LockResource(loaded)), SizeofResource(module, found) };
}

auto Lines(std::string_view text) -> std::vector<std::string> {
	std::vector<std::string> lines;
	for (size_t end = 0; end != std::string_view::npos;) {
		end = text.find('\n');
		lines.emplace_back(text.substr(0, end));
		if (end != std::string_view::npos) text.remove_prefix(end + 1);
	}
	return lines;
}

}

struct Guide::State {
	std::string        id, title;
	std::string_view   source;
	const D2RL::PluginContext* context = nullptr;

	//! area-make
	ui::ScrollArea area { "Guide", View };
	//! end
	ui::Mouse      mouse;
	bool           listWasOpen = false;

	std::vector<std::string> content; // the widgets that do not change
	int                      y = 0;   // of the next block

	struct Placed {
		Demo demo;
		int  y;
	};
	std::vector<Placed>     demos;
	std::vector<ui::Button> entries;
	int                     names = 0;

	auto Next() -> std::string { return "G" + std::to_string(names++); }
	void Write(int x, int height, std::string_view text, const ui::TextStyle& style, int width) { content.push_back(ui::TextBox(Next(), { x, y, width, height }, text, style)); }
};

Guide::Guide(const Services& services, std::string id, std::string title, const wchar_t* source) : state_(std::make_shared<State>()) {
	state_->id      = std::move(id);
	state_->title   = std::move(title);
	state_->source  = Resource(source);
	state_->context = services.context;
	if (state_->source.empty()) services.context->LogWarn(("The guide page " + state_->id + " has no source to show.").c_str());
	//! area-wheel
	services.scrolling->Add(state_->area); // the game scrolls it itself
	//! end
}

auto Guide::From(const wchar_t* source) -> Guide& {
	state_->source = Resource(source);
	return *this;
}

auto Guide::Section(std::string title) -> Guide& {
	State& s = *state_;
	if (s.y > 0) s.y += BlockGap;
	s.Write(0, 60, title, Heading, s.area.ContentWidth());
	s.y += 64;
	s.content.push_back(ui::Rectangle(s.Next(), { 0, s.y, s.area.ContentWidth(), 2 }, Line));
	s.y += 24;
	return *this;
}

auto Guide::Text(std::string_view lines) -> Guide& {
	State& s = *state_;
	for (const std::string& line : Lines(lines)) {
		s.Write(0, LineHeight, line, Prose, s.area.ContentWidth());
		s.y += LineHeight;
	}
	s.y += BlockGap / 2;
	return *this;
}

auto Guide::Params(std::initializer_list<Param> params) -> Guide& {
	State& s = *state_;
	for (const Param& param : params) {
		s.Write(20, LineHeight, param.name, Name, ParamName);
		for (const std::string& line : Lines(param.meaning)) {
			s.Write(ParamName + 40, LineHeight, line, Prose, s.area.ContentWidth() - ParamName - 40);
			s.y += LineHeight;
		}
		s.y += 6;
	}
	s.y += BlockGap / 2;
	return *this;
}

auto Guide::Code(std::string_view snippet) -> Guide& {
	State&     s     = *state_;
	const auto lines = Snippet(s.source, snippet);
	if (lines.empty()) s.context->LogWarn(("The guide page " + s.id + " has no code named " + std::string(snippet)).c_str());
	const int height = static_cast<int>(lines.size()) * LineHeight + 2 * CodePadding;
	s.content.push_back(ui::Rectangle(s.Next(), { 0, s.y, s.area.ContentWidth(), height }, CodeBack));
	s.y += CodePadding;
	for (const CodeLine& line : lines) {
		const int x = CodePadding + line.indent * Indent;
		if (!line.text.empty()) s.Write(x, LineHeight, line.text, Source, s.area.ContentWidth() - x);
		s.y += LineHeight;
	}
	s.y += CodePadding + 16;
	return *this;
}

auto Guide::Run(Demo demo) -> Guide& {
	State&    s      = *state_;
	const int height = demo.height;
	s.demos.push_back({ std::move(demo), s.y });
	s.y += height + BlockGap;
	return *this;
}

auto Guide::Example(std::string title, std::string_view snippet, Demo demo) -> Guide& {
	State& s = *state_;
	s.Write(0, 48, title, Caption, s.area.ContentWidth());
	s.y += 56;
	Code(snippet);
	return Run(std::move(demo));
}

auto Guide::Entry(const std::string& page, std::string label, std::string_view api, std::string_view about) -> Guide& {
	State& s = *state_;
	const int top = s.y;
	s.entries.emplace_back(Go(page), std::move(label), ui::Position { 0, top }, ui::SmallButton);
	s.Write(420, LineHeight, api, Name, s.area.ContentWidth() - 420);
	s.y += LineHeight;
	for (const std::string& line : Lines(about)) {
		s.Write(420, LineHeight, line, Prose, s.area.ContentWidth() - 420);
		s.y += LineHeight;
	}
	s.y = std::max(s.y, top + ui::SmallButton.height) + 24;
	return *this;
}

auto Guide::Page(bool index) -> d2rlui::Page {
	const auto state = state_;
	return {
		.id = state->id,
		.layout =
		    [state, index](const std::string& panelName) {
			    State&          s = *state;
			    ui::PanelLayout layout { panelName, "Close", Screen };
			    if (!index) {
				    layout = FullPage(panelName, s.title.c_str());
			    } else {
				    layout.Add(ui::WheelSurface(Screen));
				    layout.Add(ui::Rectangle("Back", Screen, Backdrop));
				    layout.Add(ui::TextBox("Heading", { -1560, -1050, 2900, 60 }, s.title, ui::TitleStyle));
				    layout.Add(ui::CloseButton("Close", { 1550, -1040 }).Json());
			    }
			    std::vector<std::string> content = s.content;
			    for (const ui::Button& button : s.entries) content.push_back(button.Json());
			    for (size_t i = 0; i < s.demos.size(); ++i) {
				    const auto& placed = s.demos[i];
				    if (!placed.demo.json) continue;
				    content.push_back(ui::Container("Demo" + std::to_string(i), { CodePadding, placed.y, s.area.ContentWidth() - CodePadding, placed.demo.height }, placed.demo.json()));
			    }
			    //! area-json
			    layout.Add(s.area.Json(content, s.y + EndSpace));
			    //! end
			    return layout.Json();
		    },
		.bind =
		    [state, index](const ui::Ui& gui, ui::WidgetHandle panel, bool) {
			    State& s = *state;
			    if (!index) BindFullPage(gui, panel);
			    else ui::CloseButton("Close", { 1550, -1040 }).Bind(gui, panel);
			    //! area-bind
			    s.area.Bind(gui, panel);
			    //! end
			    for (ui::Button& button : s.entries) button.Bind(gui, panel);
			    for (auto& placed : s.demos) {
				    if (placed.demo.bind) placed.demo.bind(gui, panel);
			    }
			    s.mouse.Reset();
			    s.listWasOpen = false;
		    },
		.frame =
		    [state](const ui::Ui& gui) {
			    State& s = *state;
			    s.mouse.Update();
			    //! area-frame
			    ui::Mouse inView = s.mouse;
			    // No control under an open dropdown list, or outside the view, gets the press.
			    const bool listOpen = ui::Dropdown::OpenList(gui) != ui::NoItem;
			    if (listOpen || s.listWasOpen || !s.area.Contains(gui, inView)) inView.Swallow();
			    s.listWasOpen = listOpen;
			    //! end
			    for (auto& placed : s.demos) {
				    if (placed.demo.frame) placed.demo.frame(gui, inView);
			    }
		    },
		.closed =
		    [state](const ui::Ui& gui) {
			    for (auto& placed : state->demos) {
				    if (placed.demo.closed) placed.demo.closed(gui);
			    }
			    //! area-closed
			    state->area.Closed();
			    //! end
		    },
		.command =
		    [state](const ui::Ui& gui, std::string_view command) {
			    for (auto& placed : state->demos) {
				    if (placed.demo.command && placed.demo.command(gui, command)) return true;
			    }
			    return false;
		    },
	};
}

}
