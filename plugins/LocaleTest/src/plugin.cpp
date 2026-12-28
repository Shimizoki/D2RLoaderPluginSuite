// A temporary plugin that shows where D2RLoader resolves string keys of a plugin. Open it with the console command
// loctest. Every translation starts with its language code, so the screen shows which one was used. The log has the
// results of the lookups by key.
#include <d2rl_ui/d2rl_ui.hpp>

#include <D2RLPlugin/api.h>
#include <D2RLPlugin/version.h>

#include <atomic>
#include <cstring>
#include <string>
#include <string_view>

namespace ui = d2rl_ui;

namespace {

#define NS "shimizoki-locale-test"

constexpr char PluginId[]    = NS;
constexpr char PanelName[]   = NS "/LocaleTest";
constexpr char LayoutPath[]  = "data/global/ui/layouts/" NS "/LocaleTesthd.json";
constexpr char StringsPath[] = "data/local/lng/strings/d2rloader/" NS "/text.json";

constexpr const char* Languages[] { "enUS", "zhTW", "deDE", "esES", "frFR", "itIT", "koKR", "plPL", "esMX", "jaJP", "ptBR", "ruRU", "zhCN" };
constexpr const char* Keys[] { "Title", "TextBox", "Mixed", "Button", "Tooltip", "ItemA", "ItemB", "Hint", "SetText", "Lookup", "Action", "Category" };

constexpr D2RL::PluginInfo Info {
	.infoSize    = D2RL::PluginInfoSize,
	.abiVersion  = D2RL_PLUGIN_ABI_VERSION,
	.id          = PluginId,
	.name        = "Locale Test",
	.version     = "0.1.0",
	.author      = "Shimizoki",
	.description = "Temporary. Shows where string keys are resolved.",
	.flags       = D2RL::PluginFlags::Client,
};

ui::Ui                           Gui;
const D2RL::ResourceService*     Resources = nullptr;
const D2RL::PanelService*        Panels    = nullptr;
const D2RL::ThreadService*       Threads   = nullptr;
const D2RL::LocalizationService* Strings   = nullptr;
std::atomic_bool                 Changed   = false;

// Every language for each key, except OnlyEnglish: that one shows what a missing translation looks like.
auto StringsJson() -> std::string {
	std::string json = "[";
	for (const char* key : Keys) {
		json += std::string(R"({"Key":")") + key + '"';
		for (const char* language : Languages) json += std::string(",\"") + language + "\":\"" + language + " " + key + '"';
		json += "},";
	}
	return json + R"({"Key":"OnlyEnglish","enUS":"enUS OnlyEnglish"}])";
}

auto Lookup(const char* key) -> std::string {
	char       text[256] {};
	const auto result = Strings->getStringByKey(Gui.context, key, text, sizeof(text), nullptr);
	Gui.context->LogInfo((std::string("LOCALE getStringByKey(") + key + ") = result " + std::to_string(static_cast<uint32_t>(result)) + " '" + text + "'").c_str());
	return result == D2RL::Localization::Result::Success ? std::string(text) : "not found: " + std::string(key);
}

void LogLanguage() {
	if (!D2RL::HasLocalizationServiceField(Strings, D2RL::LocalizationServiceGetLanguageFieldEnd)) return;
	D2RL::Localization::LanguageInfo info { .structSize = D2RL::Localization::LanguageInfoSize };
	const auto                       result = Strings->getLanguage(Gui.context, &info);
	Gui.context->LogInfo(("LOCALE getLanguage = result " + std::to_string(static_cast<uint32_t>(result)) + " '" + info.code + "'").c_str());
}

ui::CloseButton Close { "Close", { 500, -370 } };
ui::Button      Button { "Button", "@" NS ":Button", { -180, 40 }, ui::SmallButton };
ui::Dropdown    Items { "Items", -240, 150, { "@" NS ":ItemA", "@" NS ":ItemB" }, 480 };
ui::Label       SetRef { "SetRef" };
ui::Label       SetLooked { "SetLooked" };

auto Layout() -> std::string {
	ui::PanelLayout layout { PanelName, "Close", { -600, -400, 1200, 800 } };
	layout.Add(ui::Element("RectangleWidget", "Back", ui::Fields(ui::Box { -600, -400, 1200, 800 }).Raw("color", "[0.05,0.05,0.06,0.95]")));
	const auto row = [&](const char* name, int y, const std::string& text) { layout.Add(ui::TextBox(name, { -550, y, 1100, 45 }, text)); };
	row("Title", -370, "1 heading: @" NS ":Title");
	row("TextBox", -310, "2 text box: @" NS ":TextBox");
	row("Mixed", -260, "3 mixed: @" NS ":Mixed: 5 of 10");
	row("Missing", -210, "4 English only: '@" NS ":OnlyEnglish'");
	row("Game", -160, "5 game text: @d2r:strCancel");
	row("SetRef", -110, "");
	row("SetLooked", -60, "");
	row("TooltipText", -10, "8 tooltip: hover the square button. 9 button and 10 dropdown are below.");
	layout.Add(ui::Element("ButtonWidget", "Tip",
	    ui::Fields(ui::Position { 420, 40 }).Text("filename", R"(PANEL\closebtn_4x)").Int("hoveredFrame", 3).Text("tooltipString", "@" NS ":Tooltip")));
	layout.Add(Button.Json());
	layout.Add(ui::Element("RectangleWidget", "InputBack", ui::Fields(ui::Box { -300, 260, 600, 50 }).Raw("color", "[0,0,0,0.9]")));
	layout.Add(ui::Element("InputTextBoxWidget", "Input",
	    ui::Fields(ui::Box { -300, 260, 600, 50 })
	        .Int("maxStringLength", 32)
	        .Bool("canInsertNewlines", false)
	        .Text("backgroundColor", "$FontColorTransparent")
	        .Text("fontType", "12ptF")
	        .Raw("fontStyle", R"({"fontFace":"BlizzardGlobal","fontColor":"$FontColorWhite","pointSize":"$SmallFontSize"})")
	        .Raw("hint", R"({"text":"@)" NS R"(:Hint","style":"$StyleModalDialogDescription"})")));
	layout.Add(Close.Json());
	layout.Add(Items.Json()); // last, so its list is above the rest
	return layout.Json();
}

ui::PanelGroup Group {
	{ {
	    .id     = "LocaleTest",
	    .name   = PanelName,
	    .path   = LayoutPath,
	    .layout = Layout,
	    .bind =
	        [](ui::WidgetHandle panel, bool) {
		        Close.Bind(Gui, panel);
		        Button.Bind(Gui, panel);
		        Items.Bind(Gui, panel);
		        (void)Items.Select(Gui, 0);
		        SetRef.Bind(Gui, panel);
		        SetLooked.Bind(Gui, panel);
		        LogLanguage();
		        SetRef.Set(Gui, "6 setText with a reference: @" NS ":SetText");
		        SetLooked.Set(Gui, "7 setText after a lookup: " + Lookup("Lookup"));
		        // Game names by key, to see if these keys exist.
		        (void)Lookup("d2r:Blood Moor");
		        (void)Lookup("d2r:Andariel");
		        (void)Lookup("OnlyEnglish");
	        },
	    .refresh   = [] {},
	    .frame     = {},
	    .closed    = {},
	    .textEntry = true,
	} },
	{
	    .has     = [](bool) { return false; },
	    .apply   = [] {},
	    .discard = [](bool) {},
	    .ask     = [](bool) {},
	},
	Changed,
};

void __cdecl OnLanguage(const D2RL::PluginContext* context, const D2RL::Localization::LanguageChangedEvent* event, void*) noexcept {
	context->LogInfo((std::string("LOCALE language changed from ") + event->previousCode + " to " + event->currentCode).c_str());
}

auto __cdecl OnUiMessage(const D2RL::PluginContext*, const D2RL::SharedEvents::UiMessageEvent* event, void*) noexcept -> D2RL::SharedEvents::UiMessageAction {
	using D2RL::SharedEvents::UiMessageAction;
	if (event->target == nullptr || event->command == nullptr || std::strcmp(event->target, PluginId) != 0) return UiMessageAction::Continue;
	(void)Group.OnCommand(event->command);
	return UiMessageAction::Consume;
}

auto __cdecl OnHotkey(const D2RL::PluginContext*, const D2RL::Input::ActionEvent* event, void*) noexcept -> D2RL::Input::ActionResult {
	if (!D2RL::Input::HasActionEventField(event, D2RL::Input::ActionEventRequiredSize) || event->kind != D2RL::Input::ActionEventKind::Pressed) return D2RL::Input::ActionResult::Ignored;
	return Group.Toggle() ? D2RL::Input::ActionResult::Handled : D2RL::Input::ActionResult::Ignored;
}

auto __cdecl OnConsole(D2R::Game::Client*, const D2RL::ConsoleCommandContext* command, void*) noexcept -> D2RL::ConsoleCommandResult {
	if (command == nullptr || command->plugin == nullptr) return D2RL::ConsoleCommandResult::Failed;
	return Group.Toggle() ? D2RL::ConsoleCommandResult::Handled : D2RL::ConsoleCommandResult::Failed;
}

auto __cdecl InGame() noexcept -> bool { return false; }

}

D2RL_PLUGIN_EXPORT auto D2RLoaderGetPluginInfo() noexcept -> const D2RL::PluginInfo* {
	return &Info;
}

D2RL_PLUGIN_EXPORT auto D2RLoaderLoadPlugin(const D2RL::PluginContext* context) noexcept -> bool {
	if (context == nullptr) return false;
	const auto fail = [&](const char* what) {
		context->LogError((std::string("Locale Test could not start: ") + what).c_str());
		return false;
	};

	const D2RL::WidgetService*      widgets = nullptr;
	const D2RL::SharedEventService* events  = nullptr;
	const D2RL::InputService*       input   = nullptr;
	if (context->QueryService(&widgets) != D2RL::ServiceQueryResult::Success || context->QueryService(&Panels) != D2RL::ServiceQueryResult::Success
	    || context->QueryService(&Threads) != D2RL::ServiceQueryResult::Success || context->QueryService(&Resources) != D2RL::ServiceQueryResult::Success
	    || context->QueryService(&events) != D2RL::ServiceQueryResult::Success || context->QueryService(&input) != D2RL::ServiceQueryResult::Success
	    || context->QueryService(&Strings) != D2RL::ServiceQueryResult::Success) {
		return fail("a service is missing.");
	}
	Gui = { context, widgets, PluginId };
	if (!Gui.Usable()) return fail("widget functions.");

	// The strings before the layout that refers to them.
	const std::string                        json = StringsJson();
	const D2RL::Resources::ResourceRegistration strings {
		.structSize = D2RL::Resources::ResourceRegistrationSize,
		.path       = StringsPath,
		.bytes      = json.data(),
		.byteCount  = static_cast<decltype(D2RL::Resources::ResourceRegistration::byteCount)>(json.size()),
	};
	D2RL::Resources::RegistrationHandle stringsHandle = D2RL::Resources::InvalidHandle;
	if (Resources->registerResource(context, &strings, &stringsHandle) != D2RL::Resources::Result::Success) return fail("strings file.");

	if (!Group.Register(Gui, { .panels = Panels, .threads = Threads, .resources = Resources, .strings = Strings, .inGame = InGame })) return fail("panel.");

	const D2RL::SharedEvents::UiMessageListener listener {
		.structSize = D2RL::SharedEvents::UiMessageListenerSize,
		.callback   = OnUiMessage,
	};
	D2RL::SharedEvents::ListenerHandle listenerHandle = D2RL::SharedEvents::InvalidHandle;
	if (events->registerUiMessageListener(context, &listener, &listenerHandle) != D2RL::SharedEvents::Result::Success) return fail("button listener.");

	if (D2RL::HasLocalizationServiceField(Strings, D2RL::LocalizationServiceRegisterLanguageListenerFieldEnd)) {
		const D2RL::Localization::LanguageListener language { .structSize = D2RL::Localization::LanguageListenerSize, .callback = OnLanguage };
		D2RL::Localization::LanguageListenerHandle handle = 0;
		const auto                                 result = Strings->registerLanguageListener(context, &language, &handle);
		context->LogInfo(("LOCALE registerLanguageListener = result " + std::to_string(static_cast<uint32_t>(result))).c_str());
	}

	const D2RL::Input::ActionRegistration action {
		.structSize       = D2RL::Input::ActionRegistrationSize,
		.logicalId        = "toggle-panel",
		.displayName      = "fallback Action",
		.category         = "fallback Category",
		.defaultPrimary   = { .key = D2RL::Input::Key::None },
		.defaultSecondary = { .key = D2RL::Input::Key::None },
		.callback         = OnHotkey,
		.displayNameKey   = NS ":Action",
		.categoryKey      = NS ":Category",
	};
	D2RL::Input::ActionHandle actionHandle = D2RL::Input::InvalidHandle;
	if (input->registerAction(context, &action, &actionHandle) != D2RL::Input::Result::Success) context->LogWarn("Could not register the action.");

	return context->RegisterConsoleCommand("loctest", OnConsole, "Open or close the Locale Test panel.");
}

D2RL_PLUGIN_EXPORT void D2RLoaderUnloadPlugin() noexcept {}
