#pragma once

namespace d2rl_ui {

// The choices in a panel with Apply and Discard. `edit` is what the panel shows.
template <typename T>
struct Draft {
	T saved {};
	T edit {};

	auto Changed() const -> bool { return !(edit == saved); }
	void Load(const T& value) { saved = edit = value; }
	void Apply() { saved = edit; }
	void Discard() { edit = saved; }
};

}
