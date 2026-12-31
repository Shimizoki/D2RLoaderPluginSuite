#include "panel.hpp"

#include "app.hpp"
#include "profiles.hpp"

#include <d2rl_ui/d2rl_ui.hpp>
#include <d2rl_ui/form.hpp>
#include <d2rl_ui/panel_group.hpp>
#include <d2rl_ui/scroll_input.hpp>

#include <optional>
#include <string>
#include <vector>

namespace panel {

namespace {

using app::Gui;
namespace form = d2rl_ui::form;

constexpr char Name[] = "shimizoki-character-profiles/Main";

ui::PanelShell                Shell { Name, ui::shell::Dialog(1'100, 1'200), { .title = app::Text.Ref("Title") } };
std::optional<ui::ScrollArea> Area;
std::optional<form::Form>     Page;
ui::Mouse                     Mouse;
ui::ScrollInput               Scrolling;
const D2RL::ResourceService*  Resources = nullptr;

auto InGame() -> bool { return !profiles::Character().empty(); }

auto TotalChanges() -> size_t {
	size_t total = 0;
	for (size_t i = 0; i < profiles::Plugins().size(); ++i) total += profiles::Changes(i);
	return total;
}

// The name of the plugin, with the number of settings that the character has changed.
auto Title(size_t plugin) -> std::string {
	const auto& name    = profiles::Plugins()[plugin].name;
	const auto  changes = profiles::Changes(plugin);
	return changes == 0 ? name : app::Text.Get("Changed", { name, std::to_string(changes) });
}

auto PluginRows(bool supported) -> std::vector<form::Node> {
	std::vector<form::Node> rows;
	const auto&             plugins = profiles::Plugins();
	for (size_t i = 0; i < plugins.size(); ++i) {
		if (plugins[i].supported != supported) continue;
		rows.push_back(form::Toggle("P" + std::to_string(i), plugins[i].name,
		    { [i] { return profiles::Plugins()[i].managed; }, [i](bool value) { profiles::SetManaged(Gui.context, i, value); } })
		        .Title([i] { return Title(i); }));
	}
	return rows;
}

void BuildPage() {
	std::vector<form::Node> character {
		form::Value("Character", "Character", [] { return InGame() ? profiles::Character() : app::Text.Get("NotInGame"); }),
		form::Toggle("Own", "OwnSettings", { [] { return profiles::Own(); }, [](bool value) { profiles::SetOwn(Gui.context, value); } }).Enabled(InGame),
		form::Text("Hint", "Hint"),
		form::Action("Reset", "ResetLabel", "ResetButton", [] { profiles::Reset(Gui.context); }).Enabled([] { return profiles::Own() && TotalChanges() > 0; }),
	};
	std::vector<form::Node> sections { form::Section("CharacterSection", std::move(character)) };
	if (auto ours = PluginRows(true); !ours.empty()) sections.push_back(form::Section("Plugins", std::move(ours)));
	if (auto others = PluginRows(false); !others.empty()) {
		others.insert(others.begin(), form::Text("OthersHint", "OthersHint"));
		sections.push_back(form::Section("OtherPlugins", std::move(others)));
	}
	const ui::Box body = Shell.Body();
	Page.emplace("Profiles", ui::Box { 0, 0, body.width, body.height }, std::move(sections));
	Page->Load(Gui.context, Resources, app::PluginId);
}

auto Layout() -> std::string {
	Page->Localize(app::Text);
	ui::PanelLayout layout = Shell.Layout();
	layout.Add(Area->Json(*Page));
	return layout.Json();
}

void Refresh() { Page->Refresh(Gui); }

void Bind(ui::WidgetHandle panel) {
	Shell.Bind(Gui, panel);
	Area->Bind(Gui, panel);
	Page->Bind(Gui, panel);
	Mouse.Reset();
	Refresh();
}

ui::PanelGroup Group {
	{
	    {
	        .id      = "Main",
	        .name    = Name,
	        .path    = "data/global/ui/layouts/shimizoki-character-profiles/Mainhd.json",
	        .layout  = Layout,
	        .bind    = [](ui::WidgetHandle panel, bool) { Bind(panel); },
	        .refresh = Refresh,
	        .frame   =
	            [] {
		            Mouse.Update();
		            Scrolling.Frame();
		            (void)Page->Frame(Gui, Area->Clip(Gui, Mouse));
	            },
	        .closed =
	            [] {
		            Shell.Closed();
		            Area->Closed();
		            Page->Closed(Gui);
	            },
	        .command = [](std::string_view command) { if (Page->OnCommand(Gui, command)) app::Dirty = true; },
	    },
	},
	{
	    .has     = [](bool) { return false; },
	    .apply   = [] {},
	    .discard = [](bool) {},
	    .ask     = [](bool) {},
	},
	app::Dirty,
};

}

auto Register(const D2RL::ResourceService* resources, const D2RL::LocalizationService* strings, const D2RL::InputService* input, const D2RL::SharedEventService* events) -> bool {
	Resources = resources;
	Shell.Load(Gui.context, resources, app::PluginId, Scrolling);
	Area.emplace("ProfilesArea", Shell.Body());
	BuildPage();
	Scrolling.Add(*Area);
	if (!Scrolling.Listen(Gui.context, input, Gui.widgets)) Gui.context->LogInfo("This D2RLoader cannot keep the mouse wheel on the panel.");
	return Group.Register(Gui, { .panels = app::Panels, .threads = app::Threads, .resources = resources, .strings = strings, .inGame = app::IsInGame, .events = events });
}

void Rebuild() {
	BuildPage();
	if (!Group.UpdateLayouts()) Gui.context->LogWarn("Could not update the panel with the list of plugins.");
}

auto Toggle() -> bool { return Group.Toggle(); }
auto Reveal() -> bool { return Group.Reveal(); }

}
