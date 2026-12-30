// Text and pictures. A code block in the guide is the lines between "//! name" and "//! end" here.
#include "pages.hpp"

#include <d2rl_ui/label.hpp>
#include <d2rl_ui/picture.hpp>
#include <d2rl_ui/placeable.hpp>

namespace d2rlui {

namespace {

// A TextBox is only layout: there is nothing to bind. The bar behind each one shows its box.
auto Shown(std::string edge, int width, std::string textBox) -> Demo {
	Demo demo;
	demo.height = 60;
	demo.json   = [edge, width, textBox] { return std::vector<std::string> { ui::Rectangle(edge, { 0, 0, width, 60 }, { 0.2F, 0.2F, 0.22F, 0.7F }), textBox }; };
	return demo;
}

auto TextGuide(const Services& services) -> Page {
	Guide guide { services, "TextStyle", "ui::TextBox and ui::TextStyle", L"SOURCE_TEXT" };
	guide.Text("A text of the layout. Header: <d2rl_ui/layout.hpp>. A text that does not fit: wrap it, or cut it with an\nellipsis. Do not make the font smaller.")
	    .Params({
	        { "name, box", "The widget name, and { x, y, width, height }." },
	        { "color", "A color of the Options menu, such as $FontColorWhite. Light gold by default." },
	        { "size", "$SmallFontSize, $MediumFontSize (default), $MediumLargeFontSize, $LargeFontSize." },
	        { "align", "left (default), center, right." },
	        { "ellipsis", "Cut with ... and show all of it on hover." },
	        { "face", "Such as \"Formal\" or \"BlizzardGlobal\". The game's default otherwise." },
	        { "points", "A size as a number, in place of `size`." },
	    });
	//! text-default
	const std::string plain = ui::TextBox("T1", { 0, 0, 700, 60 }, "A setting label");
	//! end
	//! text-color
	const std::string red = ui::TextBox("T2", { 0, 0, 700, 60 }, "A red label", { "$FontColorRed" });
	//! end
	//! text-size
	const std::string large = ui::TextBox("T3", { 0, 0, 700, 60 }, "A title", { "$FontColorLightGold", "$LargeFontSize" });
	//! end
	//! text-align
	const std::string right = ui::TextBox("T4", { 0, 0, 700, 60 }, "Right", { "$FontColorLightGold", "$MediumFontSize", "right" });
	//! end
	//! text-face
	const std::string face = ui::TextBox("T5", { 0, 0, 700, 60 }, "Formal face", { "$FontColorLightGold", "$MediumFontSize", "left", false, "Formal" });
	//! end
	//! text-ellipsis
	const std::string cut = ui::TextBox("T6", { 0, 0, 360, 60 }, "Todas las pociones de utilidad y otras cosas",
		{ "$FontColorLightGold", "$MediumFontSize", "left", true }); // the true: ellipsis
	//! end
	guide.Example("Default", "text-default", Shown("E1", 700, plain));
	guide.Example("color", "text-color", Shown("E2", 700, red));
	guide.Example("size", "text-size", Shown("E3", 700, large));
	guide.Example("align", "text-align", Shown("E4", 700, right));
	guide.Example("face", "text-face", Shown("E5", 700, face));
	guide.Example("ellipsis", "text-ellipsis", Shown("E6", 360, cut));
	return guide.Page();
}

// ---- ui::Label and ui::Strings

//! label-make
ui::Label Count { "CountText" }; // a TextBox with the same name is in the layout
ui::Button Press { "Press", "Press", { 0, 0 }, ui::SmallButton };
int Clicks = 0;
//! end

const ui::Strings* Text = nullptr;

auto LabelGuide(const Services& services) -> Page {
	Text = services.text;
	Demo demo;
	demo.height = 100;
	demo.json   = [] {
		//! label-json
		return std::vector<std::string> { Press.Json(), ui::TextBox("CountText", { 400, 20, 900, 50 }, "") };
		//! end
	};
	demo.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		Press.Bind(gui, panel);
		//! label-bind
		Count.Bind(gui, panel);
		Count.Set(gui, Text->Get("Count", { std::to_string(Clicks) })); // a key of strings.json, with values
		//! end
	};
	demo.command = [](const ui::Ui& gui, std::string_view command) {
		//! label-set
		if (command != "Press") return false;
		Count.Set(gui, Text->Get("Count", { std::to_string(++Clicks) })); // does nothing if the text is the same
		return true;
		//! end
	};

	Guide guide { services, "Label", "ui::Label and ui::Strings", L"SOURCE_TEXT" };
	guide.Text("A Label is a text that changes while the panel is open. Strings has the plugin's words in the game's language\n(src/strings.json, embedded as SHIMIZOKI_STRINGS in plugin.rc). Headers: <d2rl_ui/label.hpp>, <d2rl_ui/strings.hpp>.")
	    .Params({
	        { "Strings::Get", "The words, for text that code sets. Values go in {0}, {1}, ..." },
	        { "Strings::Ref", "A reference, for text of a layout. The game translates it." },
	        { "Strings::Load", "Once at load: (context, resources, localization)." },
	    });
	guide.Code("label-make").Code("label-json").Code("label-bind").Code("label-set").Run(std::move(demo));

	Demo ref;
	ref.height = 60;
	ref.json   = [] {
		//! text-ref
		return std::vector<std::string> { ui::TextBox("Ref", { 0, 0, 900, 60 }, Text->Ref("Hello")) };
		//! end
	};
	guide.Example("A reference in a layout", "text-ref", std::move(ref));
	return guide.Page();
}

// ---- ui::Picture

//! picture-default
ui::Picture Icon { "Icon", { 0, 0 }, R"(PANEL\Waypoints\terror_zone_icon)" }; // name, box, art
//! end
//! picture-frame
ui::Picture Second { "Second", { 0, 0 }, R"(PANEL\Waypoints\terror_zone_icon)", 1 }; // frame
//! end
ui::Picture Toggled { "Toggled", { 400, 20 }, R"(PANEL\Waypoints\terror_zone_icon)", 1 };
ui::Button  ToggleIcon { "ToggleIcon", "Icon", { 0, 0 }, ui::SmallButton };
bool        IconShown = true;

auto PictureGuide(const Services& services) -> Page {
	Guide guide { services, "Picture", "ui::Picture", L"SOURCE_TEXT" };
	guide.Text("A picture that code can show, hide, or give another sprite. Header: <d2rl_ui/picture.hpp>.")
	    .Params({
	        { "name", "Unique on the panel." },
	        { "box", "{ x, y, width, height }. Without a size, the picture keeps its own." },
	        { "art", "A file of the game, such as PANEL\\Waypoints\\terror_zone_icon." },
	        { "frame", "Of the art. 0 by default. It cannot be changed later." },
	    });
	guide.Example("Default", "picture-default", DemoOf(90, Icon));
	guide.Example("Another frame", "picture-frame", DemoOf(90, Second));

	Demo demo = DemoOf(100, ToggleIcon, Toggled);
	demo.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		ToggleIcon.Bind(gui, panel);
		Toggled.Bind(gui, panel);
		Toggled.Show(gui, IconShown);
	};
	demo.command = [](const ui::Ui& gui, std::string_view command) {
		//! picture-show
		if (command != "ToggleIcon") return false;
		IconShown = !IconShown;
		Toggled.Show(gui, IconShown);
		return true;
		//! end
	};
	guide.Example("Show and hide", "picture-show", std::move(demo));
	guide.Section("Also").Text("Set(gui, sprite, box) gives it another sprite, such as a built card or window (see Cards and Windows).");
	return guide.Page();
}

// ---- ui::Placeable

//! place-make
ui::Placeable Group { "Group", { 0, 110, 400, 100 } };
ui::Button    Inside { "Inside", "Inside", { 0, 0 }, ui::SmallButton };
//! end
ui::Button HideGroup { "HideGroup", "Hide", { 0, 0 }, ui::SmallButton };
ui::Button MoveGroup { "MoveGroup", "Move", { 390, 0 }, ui::SmallButton };
bool       GroupShown = true, GroupMoved = false;

auto PlaceableGuide(const Services& services) -> Page {
	Demo demo;
	demo.height = 220;
	demo.json   = [] {
		//! place-json
		return std::vector<std::string> { HideGroup.Json(), MoveGroup.Json(), Group.Json({ Inside.Json() }) };
		//! end
	};
	demo.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		HideGroup.Bind(gui, panel);
		MoveGroup.Bind(gui, panel);
		//! place-bind
		Group.Bind(gui, panel);
		Inside.Bind(gui, panel);
		Group.Show(gui, GroupShown);
		//! end
	};
	demo.command = [](const ui::Ui& gui, std::string_view command) {
		//! place-command
		if (command == "HideGroup") {
			GroupShown = !GroupShown;
			Group.Show(gui, GroupShown);
		} else if (command == "MoveGroup") {
			GroupMoved = !GroupMoved;
			Group.MoveTo({ GroupMoved ? 400 : 0, 110, 400, 100 });
			Group.Show(gui, GroupShown); // a move takes effect at the next Show
		} else {
			return command == "Inside";
		}
		return true;
		//! end
	};

	Guide guide { services, "Placeable", "ui::Placeable", L"SOURCE_TEXT" };
	guide.Text("A box that shows, hides or moves what is in it. A button cannot be hidden on its own: a hidden one still\ntakes the mouse, so put it in a Placeable. Header: <d2rl_ui/placeable.hpp>.");
	guide.Code("place-make").Code("place-json").Code("place-bind").Code("place-command").Run(std::move(demo));
	return guide.Page();
}

}

auto TextPages(const Services& services) -> std::vector<Page> {
	std::vector<Page> pages;
	pages.push_back(TextGuide(services));
	pages.push_back(LabelGuide(services));
	pages.push_back(PictureGuide(services));
	pages.push_back(PlaceableGuide(services));
	return pages;
}

}
