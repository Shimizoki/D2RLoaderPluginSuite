// The input controls. A code block in the guide is the lines between "//! name" and "//! end" here.
#include "pages.hpp"

#include <d2rl_ui/checkbox.hpp>
#include <d2rl_ui/dropdown.hpp>
#include <d2rl_ui/label.hpp>
#include <d2rl_ui/slider.hpp>
#include <d2rl_ui/text_area.hpp>
#include <d2rl_ui/text_input.hpp>

namespace d2rlui {

namespace {

// ---- ui::Dropdown

//! drop-default
ui::Dropdown Pick { "Pick", 0, 0, { "First", "Second", "Third" } }; // name, x, y, items
ui::Label    Picked { "Picked" };
//! end

//! drop-width
ui::Dropdown Short { "Short", 0, 0, { "A long item that does not fit into the box", "Short" }, 360 };
//! end

ui::Dropdown Hint { "Hint", 0, 0, { "Hover me" } };
ui::Dropdown Off { "Off", 0, 0, { "Disabled" } };

//! drop-many
ui::Dropdown Many { "Many", 0, 0, // more than 15 items get a scrollbar
	{ "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16", "17", "18", "19", "20" } };
//! end

// Every dropdown needs Bind, Update, Closed and Selected.
auto DropDemo(ui::Dropdown& drop, const char* name) -> Demo {
	Demo demo = DemoOf(ui::Dropdown::Height, drop);
	demo.bind = [&drop](const ui::Ui& gui, ui::WidgetHandle panel) {
		drop.Bind(gui, panel);
		(void)drop.Select(gui, 0); // a dropdown shows nothing until it is selected
	};
	demo.frame = [&drop](const ui::Ui& gui, const ui::Mouse&) {
		drop.Update(gui); // in every UI update: it corrects the scrollbar of the open list
	};
	demo.closed = [&drop](const ui::Ui& gui) {
		drop.Closed(gui);
	};
	demo.command = [&drop, name](const ui::Ui& gui, std::string_view command) {
		if (command != name) return false; // a new selection sends the name of the dropdown
		const int index = drop.Selected(gui).value_or(0); // also makes the box show it
		(void)index;
		return true;
	};
	return demo;
}

// ---- ui::Checkbox

//! check-default
ui::Checkbox Box { "Box", 0, 0 }; // name, x, y
ui::Label    BoxState { "BoxState" };
//! end
//! check-tooltip
ui::Checkbox Tip { "Tip", 0, 0, "A tooltip on a checkbox." };
//! end
ui::Checkbox Ticked { "Ticked", 0, 0 };
ui::Checkbox Gray { "GrayBox", 0, 0 };

// ---- ui::Slider

auto Percent(int value) -> std::string { return std::to_string(value) + "%"; }

//! slide-default
int        Value = 40;
ui::Slider Plain { "Plain", { 320, 0 }, { 0, 100 }, Percent }; // name, position, range, format of the value
//! end
//! slide-scale
int        Small = 40;
ui::Slider Scaled { "Scaled", { 320, 0, ui::theme::SliderScale }, { 0, 100 }, Percent };
//! end
//! slide-last
int        Limit = 0; // 0 is "Unlimited", after the maximum
ui::Slider Last { "Last", { 320, 0 }, { 25, 60, 0 }, [](int v) { return v == 0 ? std::string("Unlimited") : std::to_string(v); } };
//! end
//! slide-steps
// A slider only counts whole stops. For steps that change size, the value is worked out from the stop: here
// 1.0x to 5.0x by 0.1, to 10x by 0.5, then to 20x by 1.
auto Tenths(int stop) -> int { return stop <= 40 ? 10 + stop : stop <= 50 ? 50 + (stop - 40) * 5 : 100 + (stop - 50) * 10; }
auto Times(int stop) -> std::string { return std::to_string(Tenths(stop) / 10) + "." + std::to_string(Tenths(stop) % 10) + "x"; }
int        Stop = 40; // 5.0x
ui::Slider Steps { "Steps", { 320, 0 }, { 0, 60 }, Times };
//! end
//! slide-tooltip
int        Hinted = 40;
ui::Slider WithTip { "WithTip", { 320, 0 }, { 0, 100 }, Percent, "A tooltip on a slider." };
//! end
int        Frozen = 25;
ui::Slider Still { "Still", { 320, 0 }, { 0, 100 }, Percent };

auto SliderDemo(ui::Slider& slider, int& value, bool enabled = true) -> Demo {
	Demo demo;
	demo.height = 70;
	demo.json   = [&slider] { return std::vector<std::string> { slider.Json() }; };
	demo.bind   = [&slider, &value, enabled](const ui::Ui& gui, ui::WidgetHandle panel) {
		slider.Bind(gui, panel);
		slider.Set(gui, value);
		slider.SetEnabled(gui, enabled);
	};
	demo.frame = [&slider, &value](const ui::Ui& gui, const ui::Mouse& mouse) {
		if (slider.Drag(gui, mouse, value)) slider.Set(gui, value); 
	};
	demo.command = [&slider, &value](const ui::Ui& gui, std::string_view command) {
		if (!slider.OnCommand(command, value)) return false;
		slider.Set(gui, value);
		return true;
	};
	return demo;
}

// ---- ui::TextInput and ui::TextArea

//! input-default
ui::TextInput Search { "Search", { 0, 0, 800, ui::TextInput::Height }, "Search monsters..." }; // name, box, placeholder
ui::Label     Typed { "Typed" };
//! end
//! input-limit
ui::TextInput Ten { "Ten", { 0, 0, 460, ui::TextInput::Height }, "At most 10", 10 };
//! end
ui::TextInput Filled { "Filled", { 0, 0, 800, ui::TextInput::Height } };
ui::TextInput Locked { "Locked", { 0, 0, 800, ui::TextInput::Height } };

auto InputDemo(ui::TextInput& input, const char* value = "", bool enabled = true) -> Demo {
	Demo demo;
	demo.height = ui::TextInput::Height;
	demo.json   = [&input] { return std::vector<std::string> { input.Json() }; };
	demo.bind   = [&input, value, enabled](const ui::Ui& gui, ui::WidgetHandle panel) {
		input.Bind(gui, panel);
		input.SetValue(gui, value);
		input.SetEnabled(gui, enabled);
	};
	demo.frame = [&input](const ui::Ui& gui, const ui::Mouse& mouse) { (void)input.Frame(gui, mouse); };
	return demo;
}

//! area-default
ui::TextArea Notes { "Notes", { 0, 0, 1300, 300 }, "Monster names, separated by commas" }; // name, box, placeholder
//! end
//! area-short
ui::TextArea Few { "Few", { 0, 0, 640, 162 }, "At most 40 characters", 40 };
//! end
ui::TextArea Shut { "Shut", { 0, 0, 640, 162 } };

auto AreaDemo(ui::TextArea& area, int height, const char* text = "", bool enabled = true) -> Demo {
	Demo demo;
	demo.height = height;
	demo.json   = [&area] { return std::vector<std::string> { area.Json() }; };
	demo.bind   = [&area, text, enabled](const ui::Ui& gui, ui::WidgetHandle panel) {
		area.Bind(gui, panel);
		area.SetText(gui, text);
		area.SetEnabled(gui, enabled);
	};
	demo.frame = [&area](const ui::Ui& gui, const ui::Mouse& mouse) {
		area.Frame(gui, mouse);
		if (area.TakeChanged()) gui.context->LogInfo(area.Text().c_str());
	};
	demo.command = [&area](const ui::Ui& gui, std::string_view command) {
		return area.OnCommand(gui, command);
	};
	demo.closed = [&area](const ui::Ui&) {
		area.Closed();
	};
	return demo;
}

auto TextInputGuide(const Services& services) -> Page {
	for (ui::TextInput* input : { &Search, &Ten, &Filled, &Locked }) {
		//! input-load
		input->Load(services.context, services.resources, PluginId); // once
		//! end
	}
	Guide guide { services, "TextInput", "ui::TextInput", L"SOURCE_INPUTS" };
	guide.Text("One line of text: the game's own input, with its cursor, clipboard and input method.\nA page with a text box sets Page::textEntry, or the game gets the keys too. Header: <d2rl_ui/text_input.hpp>.")
	    .Params({
	        { "id", "Unique on the panel." },
	        { "box", "The height is ui::TextInput::Height." },
	        { "placeholder", "Shown while it is empty." },
	        { "maxLength", "120 by default." },
	    });
	guide.Code("input-load");

	Demo typed = InputDemo(Search);
	typed.json = [] { return std::vector<std::string> { Search.Json(), ui::TextBox("Typed", { 840, 0, 900, ui::TextInput::Height }, "") }; };
	typed.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		Search.Bind(gui, panel);
		Typed.Bind(gui, panel);
		Search.SetValue(gui, "");
	};
	typed.frame = [](const ui::Ui& gui, const ui::Mouse& mouse) {
		//! input-frame
		// In every UI update. True when the text changed.
		if (Search.Frame(gui, mouse)) Typed.Set(gui, "You typed: " + Search.Value());
		//! end
	};
	guide.Example("Default", "input-default", { .height = 0 });
	guide.Code("input-frame").Run(std::move(typed));
	guide.Example("maxLength", "input-limit", InputDemo(Ten));
	Demo filled = InputDemo(Filled);
	filled.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		//! input-value
		Filled.Bind(gui, panel);
		Filled.SetValue(gui, "Andariel"); // after Bind
		//! end
	};
	guide.Example("A value", "input-value", std::move(filled));
	Demo locked = InputDemo(Locked);
	locked.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		Locked.Bind(gui, panel);
		Locked.SetValue(gui, "Andariel");
		//! input-off
		Locked.SetEnabled(gui, false); // after Bind
		//! end
	};
	guide.Example("Disabled", "input-off", std::move(locked));
	Page page      = guide.Page();
	page.textEntry = true;
	return page;
}

auto TextAreaGuide(const Services& services) -> Page {
	for (ui::TextArea* area : { &Notes, &Few, &Shut }) {
		//! area-load
		area->Load(services.context, services.resources, services.input, PluginId); // once
		services.scrolling->Add(area->Lines());                                    // the mouse wheel
		//! end
	}
	Guide guide { services, "TextArea", "ui::TextArea", L"SOURCE_INPUTS" };
	guide.Text("Several lines, drawn by the library: cursor, selection, clipboard, scrolling.\nA page with a text box sets Page::textEntry. Header: <d2rl_ui/text_area.hpp>.")
	    .Params({
	        { "id", "Unique on the panel." },
	        { "box", "Any size. The height decides how many lines show." },
	        { "placeholder", "Shown while it is empty." },
	        { "maxCharacters", "4000 by default." },
	    });
	Demo notes = AreaDemo(Notes, 300);
	notes.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		//! area-bind
		Notes.Bind(gui, panel); // after every open
		Notes.SetText(gui, "Andariel, Duriel, Mephisto, Diablo, Baal");
		//! end
	};
	notes.frame = [](const ui::Ui& gui, const ui::Mouse& mouse) {
		//! area-frame
		Notes.Frame(gui, mouse); // in every UI update
		if (Notes.TakeChanged()) gui.context->LogInfo(Notes.Text().c_str());
		//! end
	};
	notes.command = [](const ui::Ui& gui, std::string_view command) {
		//! area-command
		return Notes.OnCommand(gui, command); // the arrows of the scrollbar
		//! end
	};
	notes.closed = [](const ui::Ui&) {
		//! area-closed
		Notes.Closed(); // gives the keyboard back: do not leave it out
		//! end
	};
	guide.Section("Use").Code("area-default").Code("area-load").Code("area-bind").Code("area-frame").Code("area-command").Code("area-closed").Run(std::move(notes));
	guide.Section("Change a parameter");
	guide.Example("A low box, at most 40 characters", "area-short", AreaDemo(Few, 162));
	Demo shut = AreaDemo(Shut, 162);
	shut.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		Shut.Bind(gui, panel);
		Shut.SetText(gui, "Andariel");
		//! area-off
		Shut.SetEnabled(gui, false); // after Bind
		//! end
	};
	guide.Example("Disabled", "area-off", std::move(shut));
	Page page      = guide.Page();
	page.textEntry = true;
	return page;
}

auto DropGuide(const Services& services) -> Page {
	Guide guide { services, "Dropdown", "ui::Dropdown", L"SOURCE_INPUTS" };
	guide.Text("The dropdown of the Options menu. Header: <d2rl_ui/dropdown.hpp>.")
	    .Params({
	        { "name", "Unique on the panel. It is also the command of a new selection." },
	        { "x, y", "Of the closed box. There is no scale." },
	        { "items", "The choices." },
	        { "width", "Of the closed box. 625 (ui::Dropdown::Width) by default." },
	    });

	Demo picked = DropDemo(Pick, "Pick");
	picked.json = [] { return std::vector<std::string> { ui::TextBox("Picked", { 680, 0, 800, ui::Dropdown::Height }, ""), Pick.Json() }; };
	picked.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		//! drop-bind
		Pick.Bind(gui, panel);    // after every open
		(void)Pick.Select(gui, 0); // a dropdown shows nothing until it is selected
		//! end
		Picked.Bind(gui, panel);
	};
	picked.frame = [](const ui::Ui& gui, const ui::Mouse&) {
		//! drop-frame
		Pick.Update(gui); // in every UI update: it corrects the scrollbar of the open list
		//! end
	};
	picked.closed = [](const ui::Ui& gui) {
		//! drop-closed
		Pick.Closed(gui);
		//! end
	};
	picked.command = [](const ui::Ui& gui, std::string_view command) {
		//! drop-command
		if (command != "Pick") return false; // a new selection sends the name of the dropdown
		Picked.Set(gui, "Selected item " + std::to_string(Pick.Selected(gui).value_or(0))); // Selected also shows it in the box
		return true;
		//! end
	};
	guide.Section("Use").Code("drop-default").Code("drop-bind").Code("drop-frame").Code("drop-command").Code("drop-closed").Run(std::move(picked));
	guide.Section("Change a parameter");
	guide.Example("width: a long item is cut with ...", "drop-width", DropDemo(Short, "Short"));

	//! drop-tooltip
	Hint.SetTooltip("A tooltip on a dropdown."); // before Json
	//! end
	guide.Example("Tooltip", "drop-tooltip", DropDemo(Hint, "Hint"));

	Demo off = DropDemo(Off, "Off");
	off.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		Off.Bind(gui, panel);
		(void)Off.Select(gui, 0);
		//! drop-off
		Off.SetEnabled(gui, false); // after Bind
		//! end
	};
	guide.Example("Disabled", "drop-off", std::move(off));
	guide.Example("Many items", "drop-many", DropDemo(Many, "Many"));
	return guide.Page();
}

auto CheckboxGuide(const Services& services) -> Page {
	Guide guide { services, "Checkbox", "ui::Checkbox", L"SOURCE_INPUTS" };
	guide.Text("The checkbox of the game. The game changes it on a click, and Checked() reads it.\nHeader: <d2rl_ui/checkbox.hpp>.")
	    .Params({ { "name", "Unique on the panel. It is also the command of a click." }, { "x, y", "Of the box, ui::Checkbox::Size (70) square." }, { "tooltip", "Optional." } });

	Demo box;
	box.height = ui::Checkbox::Size;
	box.json   = [] { return std::vector<std::string> { Box.Json(), ui::TextBox("BoxState", { 100, 0, 600, ui::Checkbox::Size }, "") }; };
	box.bind   = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		Box.Bind(gui, panel);
		BoxState.Bind(gui, panel);
	};
	box.command = [](const ui::Ui& gui, std::string_view command) {
		//! check-command
		if (command != "Box") return false;
		BoxState.Set(gui, Box.Checked(gui, false) ? "On" : "Off"); // the second argument is used if it cannot be read
		return true;
		//! end
	};
	guide.Example("Default", "check-default", { .height = 0 });
	guide.Code("check-command").Run(std::move(box));
	guide.Example("Tooltip", "check-tooltip", DemoOf(ui::Checkbox::Size, Tip));

	Demo ticked = DemoOf(ui::Checkbox::Size, Ticked);
	ticked.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		Ticked.Bind(gui, panel);
		//! check-set
		Ticked.Set(gui, true);
		//! end
	};
	guide.Example("Set from code", "check-set", std::move(ticked));

	Demo gray = DemoOf(ui::Checkbox::Size, Gray);
	gray.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		Gray.Bind(gui, panel);
		//! check-off
		Gray.SetEnabled(gui, false); // gray, takes no click
		//! end
	};
	guide.Example("Disabled", "check-off", std::move(gray));
	return guide.Page();
}

auto SliderGuide(const Services& services) -> Page {
	Guide guide { services, "Slider", "ui::Slider", L"SOURCE_INPUTS" };
	guide.Text("The slider of the Options menu, with its value to the left. Header: <d2rl_ui/slider.hpp>.")
	    .Params({
	        { "name", "Unique on the panel." },
	        { "at", "{ x, y, scale } of the slider. The value is left of it." },
	        { "range", "{ min, max, last }. `last` is one more stop after max, for a value such as Unlimited." },
	        { "format", "int to text, for the value." },
	        { "tooltip", "Optional." },
	        { "valueWidth", "Of the value text. 310 by default." },
	    });
	Demo plain = SliderDemo(Plain, Value);
	plain.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		//! slide-bind
		Plain.Bind(gui, panel); // after every open
		Plain.Set(gui, Value);
		//! end
	};
	plain.frame = [](const ui::Ui& gui, const ui::Mouse& mouse) {
		//! slide-frame
		if (Plain.Drag(gui, mouse, Value)) Plain.Set(gui, Value); // in every UI update
		//! end
	};
	plain.command = [](const ui::Ui& gui, std::string_view command) {
		//! slide-command
		if (!Plain.OnCommand(command, Value)) return false; // the arrows
		Plain.Set(gui, Value);
		return true;
		//! end
	};
	guide.Section("Use").Code("slide-default").Code("slide-bind").Code("slide-frame").Code("slide-command").Run(std::move(plain));
	guide.Section("Change a parameter");
	guide.Example("Scale: the one of the setting rows", "slide-scale", SliderDemo(Scaled, Small));
	guide.Example("Steps that change size", "slide-steps", SliderDemo(Steps, Stop));
	guide.Example("A last stop", "slide-last", SliderDemo(Last, Limit));
	guide.Example("Tooltip", "slide-tooltip", SliderDemo(WithTip, Hinted));
	Demo still = SliderDemo(Still, Frozen);
	still.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		Still.Bind(gui, panel);
		Still.Set(gui, Frozen);
		//! slide-off
		Still.SetEnabled(gui, false); // after Bind
		//! end
	};
	guide.Example("Disabled", "slide-off", std::move(still));
	return guide.Page();
}

}

auto InputPages(const Services& services) -> std::vector<Page> {
	std::vector<Page> pages;
	pages.push_back(TextInputGuide(services));
	pages.push_back(TextAreaGuide(services));
	pages.push_back(DropGuide(services));
	pages.push_back(CheckboxGuide(services));
	pages.push_back(SliderGuide(services));
	return pages;
}

}
