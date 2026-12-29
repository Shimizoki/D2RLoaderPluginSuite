#include "sort_arrows.hpp"

#include <utility>

namespace d2rl_ui {

namespace {

// The frames of the scroll arrows: gray, and gold.
constexpr uint32_t Dim    = 2;
constexpr uint32_t Bright = 3;

}

SortArrows::SortArrows(std::string name, const Position& at, float scale) : name_(std::move(name)), at_(at), scale_(scale) {}

auto SortArrows::Json() const -> std::string {
	const auto arrow = [&](const char* suffix, const char* filename, int y) {
		return Element("ButtonWidget", name_ + suffix, Fields(Position { at_.x, at_.y + y, scale_ }).Text("filename", filename).Int("pressedFrame", 1).Int("hoveredFrame", 3).Text("sound", "cursor_menu_select_hd"));
	};
	return Join({ arrow("Up", R"(FrontEnd\HD\Final\FrontEnd_ScrollUpBtn)", 0), arrow("Down", R"(FrontEnd\HD\Final\FrontEnd_ScrollDownBtn)", HeightAt(scale_) / 2) });
}

void SortArrows::Bind(const Ui& ui, WidgetHandle panel) {
	up_   = ui.Connect(panel, name_ + "Up");
	down_ = ui.Connect(panel, name_ + "Down");
}

void SortArrows::Set(const Ui& ui, State state) const {
	const auto frame = [&](State own) { return state == own ? Bright : Dim; };
	(void)ui.widgets->setButtonFrame(ui.context, up_, frame(State::Up));
	(void)ui.widgets->setButtonFrame(ui.context, down_, frame(State::Down));
}

auto SortArrows::Clicked(std::string_view command) const -> State {
	if (command == name_ + "Up") return State::Up;
	return command == name_ + "Down" ? State::Down : State::Off;
}

}
