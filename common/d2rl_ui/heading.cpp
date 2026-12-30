#include "heading.hpp"

#include <utility>

namespace d2rl_ui {

namespace {

constexpr const char* DividerArt  = R"(PauseMenu\Divider)";
constexpr const char* DividerFile = "data/hd/global/ui/pausemenu/divider.sprite";

}

Heading::Heading(std::string name, const Box& box, std::string title) : name_(std::move(name)), box_(box), title_(std::move(title)) {}

auto Heading::Parts() const -> std::vector<std::string> {
	return {
		TextBox(name_ + "Title", { 0, 0, box_.width, box_.height }, title_, text_style::Heading),
		Element("ImageWidget", name_ + "Divider", Fields(DividerBox()).Text("filename", DividerArt)),
	};
}

auto Heading::Json() const -> std::string { return Container(name_, box_, Parts()); }

// The game's picture at another width. D2R does not fit it to the box of the widget, so this cuts it and does not stretch
// it. The widget keeps what it has if the picture can't be read.
void Heading::Bind(const Ui& ui, WidgetHandle panel) { card_art::Show(ui, panel, source_, name_ + "Divider", DividerFile, DividerBox(), "form_divider", sprite_); }

}
