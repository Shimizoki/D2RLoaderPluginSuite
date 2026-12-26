#include "label.hpp"

#include <utility>

namespace d2rl_ui {

Label::Label(std::string name) : name_(std::move(name)) {}

void Label::Bind(const Ui& ui, WidgetHandle panel) {
	shown_.reset();
	widget_ = ui.Find(panel, name_);
}

void Label::Set(const Ui& ui, const std::string& text) {
	if (shown_ != text && ui.widgets->setText(ui.context, widget_, text.c_str()) == Ok) shown_ = text;
}

}
