#include "act_tabs.hpp"

namespace d2rl_ui {

namespace {

constexpr int Width = 865; // five tabs of the game's own width

}

ActTabs::ActTabs(const Position& at)
    : border_ { at.x + 2, at.y + TabArt::Height - 1, 862, 1'112 }, tabs_("ActTabs", { "I", "II", "III", "IV", "V" }, at.x, at.y, Width) {
	tabs_.SetTextSize("$MediumLargeFontSize");
	tabs_.AddSprites(sprites_);
	borders_.Add(BorderStyle::Gold, border_);
}

void ActTabs::Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) {
	(void)sprites_.Load(context, resources, pluginId);
	(void)borders_.Load(context, resources, pluginId);
}

auto ActTabs::Json() const -> std::string { return tabs_.Json(sprites_, { borders_.Image(BorderStyle::Gold, "ActTabsBorder", border_) }); }

void ActTabs::Bind(const Ui& ui, WidgetHandle panel) {
	(void)sprites_.Make(); // only if it did not happen at startup
	(void)borders_.Make();
	tabs_.Bind(ui, panel);
}

void ActTabs::Set(const Ui& ui, int act) { tabs_.Choose(ui, static_cast<size_t>(act - 1)); }

auto ActTabs::OnCommand(const Ui& ui, std::string_view command, int& act) -> bool {
	const auto tab = tabs_.OnCommand(ui, command);
	if (tab) act = static_cast<int>(*tab) + 1;
	return tab.has_value();
}

}
