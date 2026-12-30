// A guide page: one ui::ScrollArea with text, parameter tables, and examples. An example is its code, and under it what
// that code makes. This file is the frame of the guide and not an example of the library; the examples are in pages/.
#pragma once

#include "page.hpp"

#include <d2rl_ui/mouse.hpp>

#include <initializer_list>
#include <memory>

namespace d2rlui {

// What runs below the code of an example. Positions are relative to its top left corner.
struct Demo {
	int height = 100;

	std::function<std::vector<std::string>()>                 json;
	std::function<void(const ui::Ui&, ui::WidgetHandle panel)> bind;    // after every open
	std::function<void(const ui::Ui&, const ui::Mouse&)>       frame;   // the mouse is set aside outside the view
	std::function<bool(const ui::Ui&, std::string_view)>       command; // a click
	std::function<void(const ui::Ui&)>                         closed;
};

// The demo of controls that only need Json() and Bind().
template <class... Controls> auto DemoOf(int height, Controls&... controls) -> Demo {
	return {
		.height = height,
		.json   = [&controls...] { return std::vector<std::string> { controls.Json()... }; },
		.bind   = [&controls...](const ui::Ui& gui, ui::WidgetHandle panel) { (controls.Bind(gui, panel), ...); },
	};
}

struct Param {
	const char* name;
	const char* meaning;
};

class Guide {
public:
	// `source` is the name of the RCDATA resource with the file that makes this page (plugin.rc).
	Guide(const Services& services, std::string id, std::string title, const wchar_t* source);

	auto From(const wchar_t* source) -> Guide&; // the code after this is of a different file
	auto Section(std::string title) -> Guide&;
	auto Text(std::string_view lines) -> Guide&; // one paragraph; '\n' starts a new line
	auto Params(std::initializer_list<Param> params) -> Guide&;
	auto Code(std::string_view snippet) -> Guide&;
	auto Example(std::string title, std::string_view snippet, Demo demo) -> Guide&;
	auto Run(Demo demo) -> Guide&; // without code of its own

	// An entry of the index: a button to a page, what it is about, and a few lines.
	auto Entry(const std::string& page, std::string label, std::string_view api, std::string_view about) -> Guide&;

	// The page. `index` for the index itself, which has no Back button.
	auto Page(bool index = false) -> d2rlui::Page;

private:
	struct State;
	std::shared_ptr<State> state_;
};

}
