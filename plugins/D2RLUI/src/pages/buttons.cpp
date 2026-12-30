// The buttons of the library. A code block in the guide is the lines between "//! name" and "//! end" here.
#include "pages.hpp"

#include <d2rl_ui/button_art.hpp>
#include <d2rl_ui/label.hpp>

#include <optional>

namespace art = d2rl_ui::button_art;

namespace d2rlui {

namespace {

ui::card_art::Source Source; // { context, resources, pluginId }: what a control needs to build art

//! default
ui::Button Ok { "Ok", "OK", { 0, 0 }, ui::SmallButton };
//! end

//! style
ui::Button Apply { "Apply", "Apply", { 0, 0 } }; // the default style is ui::OptionsButton
//! end

std::optional<ui::Button> Narrow, Fitted;

//! long
ui::Button Cut { "Cut", "Claim all rewards and close", { 0, 0 }, ui::SmallButton };
//! end

//! position
ui::Button Small { "Half", "OK", { 0, 0, 0.5F }, ui::SmallButton }; // x, y, scale of the art
//! end

//! disabled
ui::Button Gray { "Gray", "OK", { 0, 0 }, ui::SmallButton };
ui::Button Deaf { "Deaf", "OK", { 390, 0 }, ui::SmallButton };
//! end

//! click
ui::Button Count { "Count", "Count", { 0, 0 }, ui::SmallButton };
ui::Label  Clicks { "Clicks" };
int        Clicked = 0;
//! end

//! close
ui::CloseButton Cross { "Cross", { 0, 0 } };
ui::CloseButton Silent { "Silent", { 130, 0 }, false }; // false: Escape does not click it
//! end

//! square
ui::SquareButton Square { "Square", { 0, 0 }, ui::BackIcon, "A tooltip" };
//! end

//! remove
ui::RemoveButton RedX { "RedX", { 0, 0 }, "Remove" }; // the default art is ui::RedXArt
ui::RemoveButton Reject { "Reject", { 120, 0 }, "Remove", ui::RejectArt };
//! end

auto ButtonGuide(const Services& services) -> Page {
	Guide guide { services, "Button", "ui::Button", L"SOURCE_BUTTONS" };
	guide.Text("A button of the game at any width. A click arrives as a command with the name of the button.\nHeader: <d2rl_ui/button.hpp>. Widths other than the game's own: <d2rl_ui/button_art.hpp>.")
	    .Params({
	        { "name", "The widget name, unique on the panel. It is also the command of a click." },
	        { "text", "The label: plain text, or a string reference." },
	        { "at", "{ x, y, scale }. The scale is of the art, 1 by default." },
	        { "style", "ui::OptionsButton (default) or ui::SmallButton, or one from art::Sized." },
	    });

	guide.Example("Default", "default", DemoOf(100, Ok));
	guide.Example("Another style", "style", DemoOf(124, Apply));

	// The art of the game can be read only after the plugins have loaded, so these are made with the layout.
	Demo narrow;
	narrow.json = [] {
		//! width
		// In the layout, not when the plugin loads: the art of the game cannot be read yet then.
		Narrow.emplace("Narrow", "OK", ui::Position { 0, 0 }, art::Sized(Source, art::Small, 200));
		//! end
		return std::vector<std::string> { Narrow->Json() };
	};
	narrow.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) { Narrow->Bind(gui, panel); };
	guide.Example("Another width", "width", std::move(narrow));

	Demo fitted;
	fitted.json = [] {
		//! fitted
		// Also in the layout. Size the button to the label, so that nothing is cut.
		const int width = art::Width(Source, art::Small, "Claim all rewards");
		Fitted.emplace("Fitted", "Claim all rewards", ui::Position { 0, 0 }, art::Sized(Source, art::Small, width));
		//! end
		return std::vector<std::string> { Fitted->Json() };
	};
	fitted.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) { Fitted->Bind(gui, panel); };
	guide.Example("A label that is too long is cut with ...", "long", DemoOf(100, Cut));
	guide.Example("As wide as the label", "fitted", std::move(fitted));
	guide.Example("Scale", "position", DemoOf(52, Small));

	Demo disabled = DemoOf(100, Gray, Deaf);
	disabled.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		Gray.Bind(gui, panel);
		Deaf.Bind(gui, panel);
		//! disabled
		// After Bind.
		Gray.SetEnabled(gui, false);       // gray, takes no click
		Deaf.SetEnabled(gui, true, false); // normal art, takes no mouse (for example under an open list)
		//! end
	};
	guide.Example("Disabled, and not clickable", "disabled", std::move(disabled));

	Demo click;
	click.height = 100;
	click.json   = [] { return std::vector<std::string> { Count.Json(), ui::TextBox("Clicks", { 400, 20, 700, 50 }, "") }; };
	click.bind   = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		Count.Bind(gui, panel);
		Clicks.Bind(gui, panel);
		Clicks.Set(gui, "Clicked " + std::to_string(Clicked) + " times");
	};
	click.command = [](const ui::Ui& gui, std::string_view command) {
		//! click
		// The command of a click is the name of the button.
		if (command != "Count") return false;
		Clicks.Set(gui, "Clicked " + std::to_string(++Clicked) + " times");
		return true;
		//! end
	};
	guide.Example("Handle a click", "click", std::move(click));
	return guide.Page();
}

auto SmallButtonGuide(const Services& services) -> Page {
	Guide guide { services, "SmallButtons", "ui::CloseButton, ui::SquareButton, ui::RemoveButton", L"SOURCE_BUTTONS" };
	guide.Text("The small buttons of a corner, and the one that takes an entry out of a list.\nHeader: <d2rl_ui/icon_button.hpp>. Each has Json() and Bind().");

	const auto clicks = [](int height, auto&... buttons) {
		Demo demo    = DemoOf(height, buttons...);
		demo.command = [](const ui::Ui&, std::string_view command) { return command == "Cross" || command == "Silent" || command == "Square" || command == "RedX" || command == "Reject"; };
		return demo;
	};
	guide.Section("ui::CloseButton").Params({ { "name, at", "As for ui::Button." }, { "escape", "True (default): the Escape key clicks it." } });
	guide.Example("Close", "close", clicks(90, Cross, Silent));
	guide.Section("ui::SquareButton").Params({ { "icon", "A picture and its place in the button, such as ui::BackIcon." }, { "tooltip", "Optional." } });
	guide.Example("Square", "square", clicks(100, Square));
	guide.Section("ui::RemoveButton").Params({ { "tooltip", "Shown on hover." }, { "art", "ui::RedXArt (default), ui::RejectArt, or art::SmallReject(source)." } });
	guide.Example("Remove", "remove", clicks(80, RedX, Reject));
	return guide.Page();
}

}

auto ButtonPages(const Services& services) -> std::vector<Page> {
	Source = { services.context, services.resources, PluginId };
	std::vector<Page> pages;
	pages.push_back(ButtonGuide(services));
	pages.push_back(SmallButtonGuide(services));
	return pages;
}

}
