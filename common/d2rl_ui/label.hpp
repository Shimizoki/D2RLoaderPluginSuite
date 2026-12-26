#pragma once

#include "ui.hpp"

#include <optional>
#include <string>

namespace d2rl_ui {

// A text that changes while the panel is open. It remembers the last text, so a refresh without a change costs nothing.
// Put a TextBox() with the same name in the layout.
class Label {
public:
	explicit Label(std::string name);

	void Bind(const Ui& ui, WidgetHandle panel);
	void Set(const Ui& ui, const std::string& text);

private:
	std::string                name_;
	WidgetHandle               widget_ = NoItem;
	std::optional<std::string> shown_;
};

}
