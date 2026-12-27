#include "settings_menu.hpp"

#include <cstddef>
#include <cstdint>

namespace d2rl_ui::settings_menu {

namespace {

// The "settings-menu" service, version 1, of I Hate TOMLs. Only what a plugin with its own window uses.
struct InterfaceInfo {
	uint32_t structSize;
	uint32_t flags;
	void(__cdecl* open)(void*) noexcept;
	void* user;
};
struct MenuService {
	uint32_t serviceSize;
	uint32_t serviceVersion;
	void*    registerClient;
	void(__cdecl* unregisterClient)(uint64_t) noexcept;
	void*    valueChanged;
	void*    open;
	uint64_t(__cdecl* registerInterface)(const D2RL::PluginContext*, const InterfaceInfo*) noexcept;
};
static_assert(sizeof(InterfaceInfo) == 24 && sizeof(MenuService) == 48);
static_assert(offsetof(MenuService, unregisterClient) == 16 && offsetof(MenuService, registerInterface) == 40);

const D2RL::PluginContext*                             Context       = nullptr;
const D2RL::PluginCommunicationService*                Communication = nullptr;
const D2RL::ThreadService*                             Threads       = nullptr;
const D2RL::LifecycleService*                          Lifecycle     = nullptr;
D2RL::PluginCommunication::ServiceLease<MenuService>   Menu;
D2RL::Lifecycle::ListenerHandle                        Listener     = 0;
uint64_t                                               Registration = 0;
OpenPanelFn                                            OpenPanel    = nullptr;

void __cdecl OnUiThread(const D2RL::PluginContext*, void*) noexcept {
	if (OpenPanel != nullptr) OpenPanel();
}

// I Hate TOMLs calls this on the main thread of the game, after its menu closed.
void __cdecl OnGear(void*) noexcept {
	if (Threads->runOnUiThread(Context, OnUiThread, nullptr) != D2RL::Threads::Result::Success) Context->LogWarn("Could not open the panel from I Hate TOMLs.");
}

const InterfaceInfo Interface { sizeof(InterfaceInfo), 0, OnGear, nullptr };

void TryRegister() noexcept {
	if (Registration != 0) return;
	if (D2RL::PluginCommunication::Acquire(Context, Communication, "i-hate-tomls", "settings-menu", 1, sizeof(MenuService), &Menu) != D2RL::PluginCommunication::Result::Success) return;
	if (Menu && Menu->serviceSize >= sizeof(MenuService) && Menu->serviceVersion >= 1 && Menu->registerInterface != nullptr && Menu->unregisterClient != nullptr) {
		Registration = Menu->registerInterface(Context, &Interface);
	}
	if (Registration == 0) (void)Menu.Reset();
	else Context->LogInfo("The panel opens from I Hate TOMLs.");
}

void __cdecl OnTablesLoaded(const D2RL::PluginContext*, const D2RL::Lifecycle::DataTablesLoadedEvent*, void*) noexcept { TryRegister(); }

}

void Start(const D2RL::PluginContext* context, OpenPanelFn open) {
	Context   = context;
	OpenPanel = open;
	if (context->QueryService(&Communication) != D2RL::ServiceQueryResult::Success ||
	    !D2RL::HasPluginCommunicationServiceField(Communication, D2RL::PluginCommunicationServiceRequiredSize) ||
	    context->QueryService(&Threads) != D2RL::ServiceQueryResult::Success) {
		return;
	}
	TryRegister();
	if (Registration != 0) return;
	// Every plugin has loaded at this event, so I Hate TOMLs has too if it is installed.
	if (context->QueryService(&Lifecycle) != D2RL::ServiceQueryResult::Success || Lifecycle->registerDataTablesLoadedListener == nullptr) return;
	const D2RL::Lifecycle::DataTablesLoadedListener listener { .structSize = sizeof(listener), .callback = OnTablesLoaded };
	(void)Lifecycle->registerDataTablesLoadedListener(context, &listener, &Listener);
}

void Stop() noexcept {
	if (Listener != 0 && Lifecycle != nullptr && Lifecycle->unregisterDataTablesLoadedListener != nullptr) (void)Lifecycle->unregisterDataTablesLoadedListener(Context, Listener);
	Listener = 0;
	if (Registration != 0 && Menu) Menu->unregisterClient(Registration);
	Registration = 0;
	(void)Menu.Reset();
}

}
