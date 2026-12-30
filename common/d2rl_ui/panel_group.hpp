#pragma once

#include "confirm.hpp"
#include "ui.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace d2rl_ui {

// One panel of a group.
struct PanelView {
	const char* id;   // for example "MyPanel"
	const char* name; // the plugin ID and the id: "my-plugin/MyPanel"
	const char* path; // "data/global/ui/layouts/my-plugin/MyPanelhd.json"

	std::function<std::string()>                              layout;  // see PanelLayout
	std::function<void(WidgetHandle panel, bool keepChanges)> bind;    // after every open. keepChanges is true on the way from a different view
	std::function<void()>                                     refresh; // once a second, and after every change. Can be empty
	std::function<void()>                                     frame;   // in every UI update, for the mouse. Can be empty
	std::function<void()>                                     closed;  // after every close. Can be empty
	std::function<void(std::string_view command)>             command; // a click or a selection while this view is open. Can be empty
	bool textEntry = false; // the panel has a text box: no hotkeys while it has the focus
};

// Changes that need Apply. They belong to one view, the first unless `view` says so. `open` tells if that view is open now.
struct PanelChanges {
	std::function<bool(bool open)> has;
	std::function<void()>          apply;
	std::function<void(bool open)> discard;
	std::function<void(bool on)>   ask; // the panel itself must ask, because the native popup did not open
	size_t                         view = 0; // of the group
};

struct PanelServices {
	const D2RL::PanelService*        panels    = nullptr;
	const D2RL::ThreadService*       threads   = nullptr;
	const D2RL::ResourceService*     resources = nullptr;
	const D2RL::LocalizationService* strings   = nullptr; // can be null
	bool(__cdecl* inGame)() noexcept           = nullptr;
	// For the clicks. With it, the group listens for the messages to Ui::target and passes them to OnCommand and then to
	// PanelView::command. Without it, the plugin listens itself and calls OnCommand.
	const D2RL::SharedEventService* events = nullptr;
};

// Panels of one plugin that replace each other: one is open at a time, and the hotkey opens the first. It asks about
// changes without Apply before it closes, as the Options menu does. It does no work while everything is closed.
class PanelGroup {
public:
	// Any thread can set `changed` when the open panel must show new values.
	PanelGroup(std::vector<PanelView> views, PanelChanges changes, std::atomic_bool& changed);
	PanelGroup(const PanelGroup&)                    = delete;
	auto operator=(const PanelGroup&) -> PanelGroup& = delete;

	// Call this once at load.
	auto Register(const Ui& ui, const PanelServices& services) -> bool;

	// Builds the layouts again. Call this on the UI thread when their content changed. The next open uses them.
	auto UpdateLayouts() -> bool;

	auto Toggle() -> bool;    // for the hotkey
	auto Reveal() -> bool;    // opens, and leaves an open panel as it is
	void Show(size_t view);   // goes to a different view and keeps the changes
	void Update();            // shows new values in the next UI update
	auto IsOpen(size_t view) const -> bool;

	// Handles the command "Close" of a CloseButton, and the answers of the popup. Returns false for a different command.
	auto OnCommand(std::string_view command) -> bool;

private:
	static void __cdecl OnFrame(const D2RL::PluginContext* context, void* group) noexcept;
	static auto __cdecl OnUiMessage(const D2RL::PluginContext* context, const D2RL::SharedEvents::UiMessageEvent* event, void* group) noexcept -> D2RL::SharedEvents::UiMessageAction;

	void Dispatch(std::string_view command);

	void Frame();
	void QueueFrame();
	auto Open(size_t view, bool keepChanges) -> bool;
	void Close();
	void ReportClosed();
	auto AskAboutChanges() -> bool;
	void AskInPanel();

	std::vector<PanelView>                        views_;
	PanelChanges                                  changes_;
	std::atomic_bool&                             changed_;
	Ui                                            ui_;
	PanelServices                                 services_;
	std::vector<std::string>                      layouts_; // D2RLoader reads the layouts from here
	std::vector<D2RL::Resources::RegistrationHandle> resources_; // the registered layouts
	std::vector<D2RL::Panels::RegistrationHandle> handles_;
	std::optional<ConfirmPopup>                   popup_;
	std::atomic_bool                              frameQueued_ = false;
	std::optional<size_t>                         next_;                // the next frame opens this view
	std::optional<size_t>                         shown_;               // the view that was open in the last frame
	bool                                          closeWanted_ = false; // the next frame closes the panel, or asks first
	bool                                          wasOpen_     = false; // a panel was open in the last frame
	bool                                          wasInGame_   = false; // ... in a game
	uint64_t                                      openedAt_    = 0;
	uint64_t                                      askedAt_     = 0; // the native popup must be open soon after this
	std::time_t                                   shownSecond_ = 0;
};

}
