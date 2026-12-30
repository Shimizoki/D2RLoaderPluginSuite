#include "shell.hpp"

#include <utility>

namespace d2rl_ui {

namespace {

constexpr const char* BoxEdge = "[0.36,0.30,0.19,0.9]";
constexpr const char* BoxBack = "[0.02,0.02,0.02,0.6]";

// The waypoint picture: its pane is at x 136, from y 186 to 1396, with the gold line at the top of the page at y 266.
constexpr const char* PaneArt    = "data/hd/global/ui/panel/waypoints/waypoints_base.sprite";
constexpr int         ArtLeft    = 136;
constexpr int         ArtTop     = 186;
constexpr int         ArtBottom  = 1'396;
constexpr int         ArtBelow   = 264; // just above the gold line

auto Rectangle(const char* name, const Box& box, const char* color) -> std::string { return Element("RectangleWidget", name, Fields(box).Raw("color", color)); }

}

PanelShell::PanelShell(std::string name, const shell::Spec& spec, ShellProps props)
    : name_(std::move(name)), spec_(spec), props_(std::move(props)), places_(shell::PlacesOf(spec_, props_.tabs, props_.padding, props_.footer)), border_(props_.border) {
	if (border_ == shell::Border::Default) border_ = spec_.kind == shell::Kind::Side ? shell::Border::Gold : shell::Border::Box;
	if (!props_.tabs) border_ = shell::Border::None;
	if (border_ == shell::Border::Gold) borders_.Add(BorderStyle::Gold, places_.border);

	const Box& frame = places_.frame;
	if (shell::IsPicture(spec_)) {
		close_.emplace("Close", Position { frame.x + frame.width - 87, frame.y + 9 });
		return;
	}
	std::vector<int> slots;
	for (int i = 0; i < props_.actions; ++i) slots.push_back(SlotMiddle(i));
	window_.emplace("Frame", frame, Style(), props_.seed, std::move(slots));
	close_.emplace("Close", SlotButton(frame, Style(), frame.width - Style().mount.x));
	if (props_.back) back_.emplace("Back", SlotButton(frame, Style(), Style().mount.x), BackIcon);
	if (spec_.kind != shell::Kind::Side) return;

	// The pane of the waypoint panel, below the title, in strips so that it keeps its stone edge at any height.
	const int  end   = frame.height - shell::PaneEnd;
	const int  seam  = props_.seam.value_or(end - shell::PaneFoot);
	const auto strip = [&](int y, int height) { return Box { frame.x + shell::PaneX, frame.y + y, shell::PaneWidth, height }; };
	int        head  = shell::PaneY;
	if (!props_.tabs) {
		// Without tabs the gold line of the picture is left out.
		pane_[0].emplace("PaneStone", strip(head, shell::PaneStone), PaneArt, ArtLeft, ArtTop);
		head += shell::PaneStone;
	}
	pane_[1].emplace("Pane", strip(head, seam - head), PaneArt, ArtLeft, props_.tabs ? ArtTop : ArtBelow);
	pane_[2].emplace("PaneFoot", strip(seam, end - seam), PaneArt, ArtLeft, ArtBottom - (end - seam));
}

void PanelShell::Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId, ScrollInput& scrolling) {
	scrolling.Add(wheel_);
	// Without the art, a built frame stays the stretched modal of the game.
	if (window_) (void)window_->Load(context, resources, pluginId);
	for (auto& piece : pane_) {
		if (piece) piece->Load(context, resources, pluginId);
	}
	if (border_ == shell::Border::Gold) (void)borders_.Load(context, resources, pluginId);
}

auto PanelShell::Layout() const -> PanelLayout {
	const Box&  frame = places_.frame;
	PanelLayout layout(name_, props_.defaultWidget, frame);
	layout.Add(WheelSurface(frame));
	if (window_) layout.Add(window_->Json());
	else layout.Add(Image("Frame", { frame.x, frame.y }, R"(PANEL\Waypoints\Waypoints_Base)"));
	for (const auto& piece : pane_) {
		if (piece) layout.Add(piece->Json());
	}
	TextStyle title = text_style::Title;
	title.ellipsis  = true;
	layout.Add(TextBox("Heading", places_.title, props_.title, title));
	layout.Add(close_->Json());
	if (back_) layout.Add(back_->Json());
	if (border_ == shell::Border::Box) {
		// The top edge is in Border(), to be over the tabs that are not chosen.
		const Box& box = places_.border;
		layout.Add(Rectangle("ContentBack", box, BoxBack));
		layout.Add(Rectangle("ContentBottom", { box.x, box.y + box.height - 3, box.width, 3 }, BoxEdge));
		layout.Add(Rectangle("ContentLeft", { box.x, box.y, 3, box.height }, BoxEdge));
		layout.Add(Rectangle("ContentRight", { box.x + box.width - 3, box.y, 3, box.height }, BoxEdge));
	}
	return layout;
}

auto PanelShell::Border() const -> std::vector<std::string> {
	const Box& box = places_.border;
	if (border_ == shell::Border::Gold) return { borders_.Image(BorderStyle::Gold, "ShellBorder", box) };
	if (border_ == shell::Border::Box) return { Rectangle("ContentTop", { box.x, box.y, box.width, 3 }, BoxEdge) };
	return {};
}

void PanelShell::Bind(const Ui& ui, WidgetHandle panel) {
	wheel_.Bind(ui, panel);
	if (window_) window_->Bind(ui, panel);
	for (auto& piece : pane_) {
		if (piece) piece->Bind(ui, panel);
	}
	if (border_ == shell::Border::Gold) (void)borders_.Make(); // only if it did not happen at startup
	close_->Bind(ui, panel);
	if (back_) back_->Bind(ui, panel);
}

auto PanelShell::ActionSlot(int index) const -> Position { return SlotButton(places_.frame, Style(), SlotMiddle(index)); }

}
