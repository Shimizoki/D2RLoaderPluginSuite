#include "panel_group.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstring>
#include <utility>

namespace d2rl_ui {

namespace {

constexpr char     ApplyCommand[]   = "PromptApply";
constexpr char     DiscardCommand[] = "PromptDiscard";
constexpr uint64_t OpenDelayMs      = 500; // a new panel can need a moment
constexpr uint64_t PopupDelayMs     = 250;

}

PanelGroup::PanelGroup(std::vector<PanelView> views, PanelChanges changes, std::atomic_bool& changed) : views_(std::move(views)), changes_(std::move(changes)), changed_(changed) {}

auto PanelGroup::Register(const Ui& ui, const PanelServices& services) -> bool {
	ui_       = ui;
	services_ = services;
	popup_.emplace(services.strings);
	if (!ConfirmPopup::IsVerified(ui.context->loaderVersionNumber)) ui.context->LogWarn("The native popup is not verified for this D2RLoader version, so the panel asks about unsaved changes itself.");

	if (!UpdateLayouts()) return false;
	handles_.assign(views_.size(), D2RL::Panels::InvalidHandle);
	for (size_t i = 0; i < views_.size(); ++i) {
		const D2RL::Panels::PanelRegistration panel {
			.structSize = D2RL::Panels::PanelRegistrationSize,
			.flags      = views_[i].textEntry ? D2RL::Panels::PanelFlags::CloseOnEscape | D2RL::Panels::PanelFlags::TextEntry : D2RL::Panels::PanelFlags::CloseOnEscape,
			.localId    = views_[i].id,
		};
		if (services.panels->registerPanel(ui.context, &panel, &handles_[i]) != D2RL::Panels::Result::Success) return false;
	}
	if (services.events == nullptr) return true;

	const D2RL::SharedEvents::UiMessageListener listener {
		.structSize = D2RL::SharedEvents::UiMessageListenerSize,
		.callback   = OnUiMessage,
		.userData   = this,
	};
	D2RL::SharedEvents::ListenerHandle handle = D2RL::SharedEvents::InvalidHandle;
	if (services.events->registerUiMessageListener(ui.context, &listener, &handle) == D2RL::SharedEvents::Result::Success) return true;
	ui.context->LogError("Could not listen for the clicks of the panel.");
	return false;
}

auto __cdecl PanelGroup::OnUiMessage(const D2RL::PluginContext*, const D2RL::SharedEvents::UiMessageEvent* event, void* group) noexcept -> D2RL::SharedEvents::UiMessageAction {
	using D2RL::SharedEvents::UiMessageAction;
	auto& self = *static_cast<PanelGroup*>(group);
	if (event->target == nullptr || event->command == nullptr || std::strcmp(event->target, self.ui_.target) != 0) return UiMessageAction::Continue;
	self.Dispatch(event->command);
	return UiMessageAction::Consume;
}

// The commands of the group first, and then the open view has them. Every command can change what a panel shows.
void PanelGroup::Dispatch(std::string_view command) {
	if (!OnCommand(command)) {
		for (size_t i = 0; i < views_.size(); ++i) {
			if (!IsOpen(i)) continue;
			if (views_[i].command) views_[i].command(command);
			break;
		}
	}
	Update();
}

auto PanelGroup::UpdateLayouts() -> bool {
	layouts_.resize(views_.size());
	resources_.resize(views_.size(), D2RL::Resources::InvalidHandle);
	for (size_t i = 0; i < views_.size(); ++i) {
		auto layout = views_[i].layout();
		if (resources_[i] != D2RL::Resources::InvalidHandle) {
			if (layout == layouts_[i]) continue;
			if (services_.resources->unregisterResource(ui_.context, resources_[i]) != D2RL::Resources::Result::Success) return false;
			resources_[i] = D2RL::Resources::InvalidHandle;
		}
		layouts_[i] = std::move(layout);
		const D2RL::Resources::ResourceRegistration resource {
			.structSize = D2RL::Resources::ResourceRegistrationSize,
			.path       = views_[i].path,
			.bytes      = layouts_[i].data(),
			.byteCount  = static_cast<decltype(D2RL::Resources::ResourceRegistration::byteCount)>(layouts_[i].size()),
		};
		if (services_.resources->registerResource(ui_.context, &resource, &resources_[i]) != D2RL::Resources::Result::Success) return false;
	}
	return true;
}

auto PanelGroup::Toggle() -> bool {
	for (size_t i = 0; i < views_.size(); ++i) {
		if (!IsOpen(i)) continue;
		closeWanted_ = true;
		QueueFrame();
		return true;
	}
	if (ConfirmPopup::IsOpen(ui_)) return true; // it still asks about the last changes
	return Open(0, false);
}

auto PanelGroup::Reveal() -> bool {
	for (size_t i = 0; i < views_.size(); ++i) {
		if (IsOpen(i)) return true;
	}
	return Toggle();
}

void PanelGroup::Show(size_t view) {
	next_ = view;
	QueueFrame();
}

void PanelGroup::Update() {
	changed_ = true;
	QueueFrame();
}

auto PanelGroup::IsOpen(size_t view) const -> bool {
	D2RL::Panels::PanelInfo info { .structSize = D2RL::Panels::PanelInfoSize };
	return services_.panels->getPanelInfo(ui_.context, handles_[view], &info) == D2RL::Panels::Result::Success && info.presentationState == D2RL::Panels::PresentationState::Open;
}

auto PanelGroup::OnCommand(std::string_view command) -> bool {
	if (command == ApplyCommand) changes_.apply();
	else if (command == DiscardCommand) changes_.discard(IsOpen(changes_.view));
	else if (command != "Close") return false;
	closeWanted_ = true;
	QueueFrame();
	return true;
}

void __cdecl PanelGroup::OnFrame(const D2RL::PluginContext*, void* group) noexcept { static_cast<PanelGroup*>(group)->Frame(); }

// Runs in every UI update, but only while a panel is open. The mouse needs that. The rest runs once a second or after a change.
void PanelGroup::Frame() {
	frameQueued_ = false;
	if (next_) {
		const size_t view = *std::exchange(next_, std::nullopt);
		wasOpen_          = false; // this close is not from the player
		for (size_t i = 0; i < views_.size(); ++i) {
			if (i != view) (void)services_.panels->closePanel(ui_.context, handles_[i]);
		}
		ReportClosed();
		(void)Open(view, true);
		return;
	}
	if (std::exchange(closeWanted_, false) && !AskAboutChanges()) {
		Close();
		return;
	}
	std::optional<size_t> open;
	for (size_t i = 0; i < views_.size() && !open; ++i) {
		if (IsOpen(i)) open = i;
	}
	if (shown_ != open) ReportClosed();
	shown_ = open;
	if (!open) {
		// The game closed the panel, for example for a different one. The changes are still here, so ask about them now.
		if (std::exchange(wasOpen_, false) && wasInGame_ == services_.inGame()) (void)AskAboutChanges();
		if (next_ || GetTickCount64() - openedAt_ < OpenDelayMs) QueueFrame();
		return;
	}
	wasOpen_   = true;
	wasInGame_ = services_.inGame();
	if (askedAt_ != 0 && GetTickCount64() - askedAt_ > PopupDelayMs) {
		askedAt_ = 0;
		if (changes_.has(*open == changes_.view) && !ConfirmPopup::IsOpen(ui_)) AskInPanel();
	}

	const auto& view = views_[*open];
	if (view.frame) view.frame();
	const auto second = std::time(nullptr);
	if (changed_.exchange(false) || second != shownSecond_) {
		shownSecond_ = second;
		if (view.refresh) view.refresh();
	}
	QueueFrame();
}

void PanelGroup::QueueFrame() {
	if (frameQueued_.exchange(true)) return;
	if (services_.threads->runOnUiThread(ui_.context, OnFrame, this) == D2RL::Threads::Result::Success) return;
	frameQueued_ = false;
	ui_.context->LogWarn("Could not queue the panel update.");
}

auto PanelGroup::Open(size_t view, bool keepChanges) -> bool {
	// A layout is sized for the texts of the game, which may not have been loaded when the plugin registered it.
	if (!UpdateLayouts()) ui_.context->LogWarn("Could not update the panel layouts.");
	const auto opened = services_.panels->openPanel(ui_.context, handles_[view]);
	if (opened != D2RL::Panels::Result::Success) {
		ui_.context->LogWarn((std::string("Could not open ") + views_[view].name + ". Result " + std::to_string(static_cast<uint32_t>(opened))).c_str());
		return false;
	}
	openedAt_    = GetTickCount64();
	closeWanted_ = false;
	changed_     = true;
	WidgetHandle panel = NoItem;
	if (ui_.widgets->findPanel(ui_.context, views_[view].name, &panel) != Ok) return false;
	views_[view].bind(panel, keepChanges);
	QueueFrame();
	return true;
}

void PanelGroup::Close() {
	wasOpen_ = false;
	changes_.ask(false);
	for (size_t i = 0; i < views_.size(); ++i) {
		if (IsOpen(i)) (void)services_.panels->closePanel(ui_.context, handles_[i]);
	}
	ReportClosed();
}

void PanelGroup::ReportClosed() {
	if (!shown_) return;
	const auto& view = views_[*std::exchange(shown_, std::nullopt)];
	if (view.closed) view.closed();
}

// Returns false if there is nothing to ask.
auto PanelGroup::AskAboutChanges() -> bool {
	if (!changes_.has(IsOpen(changes_.view))) return false;
	if (ConfirmPopup::IsOpen(ui_)) return true; // it asks already
	if (popup_->ShowSettingsChanged(ui_, ApplyCommand, DiscardCommand)) askedAt_ = GetTickCount64();
	else AskInPanel();
	return true;
}

// The replacement for the native popup.
void PanelGroup::AskInPanel() {
	ui_.context->LogWarn("The native popup did not open, so the panel asks instead.");
	changes_.ask(true);
	changed_ = true;
	if (!IsOpen(changes_.view)) next_ = changes_.view;
}

}
