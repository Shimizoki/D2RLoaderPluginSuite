#include "picture.hpp"

#include <utility>

namespace d2rl_ui {

Picture::Picture(std::string name, const Box& box, std::string art, int frame) : name_(std::move(name)), box_(box), art_(std::move(art)), frame_(frame) {}

auto Picture::Json(bool shown) const -> std::string {
	if (box_.width <= 0 || box_.height <= 0) return Image(name_, { box_.x, box_.y }, art_, frame_, shown);
	Fields fields(box_);
	fields.Text("filename", art_);
	if (frame_ != 0) fields.Int("frame", frame_);
	if (!shown) fields.Bool("visible", false);
	return Element("ImageWidget", name_, fields);
}

void Picture::Bind(const Ui& ui, WidgetHandle panel) { widget_ = ui.Find(panel, name_); }

auto Picture::Set(const Ui& ui, const std::string& sprite, const Box& box) const -> bool {
	if (!D2RL::HasWidgetServiceField(ui.widgets, D2RL::WidgetServiceSetImageSpriteFieldEnd)) return false;
	const D2RL::Widgets::Rect rect { box.x, box.y, box.width, box.height };
	const auto                result = ui.widgets->setImageSprite(ui.context, widget_, sprite.c_str(), &rect);
	if (result != Ok) ui.context->LogWarn(("Could not show " + sprite + " in " + name_ + ". Result " + std::to_string(static_cast<uint32_t>(result))).c_str());
	return result == Ok;
}

void Picture::Show(const Ui& ui, bool on) const { (void)ui.widgets->setWidgetVisible(ui.context, widget_, on); }

}
