// Tests d2rl_ui with a fake widget service. The fake records what a control asks D2R to do.
#include <d2rl_ui/d2rl_ui.hpp>
#include <d2rl_ui/font_metrics.hpp>
#include <d2rl_ui/game_art.hpp>
#include <d2rl_ui/shell_model.hpp>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace ui = d2rl_ui;
using D2RL::PluginContext;
using D2RL::Widgets::Rect;
using D2RL::Widgets::Result;
using D2RL::Widgets::WidgetHandle;

// The places of the panel shell are the ones of design/panel-shell/2-layout.md.
namespace places {

namespace shell = d2rl_ui::shell;
constexpr auto Same(const ui::Box& a, const ui::Box& b) -> bool { return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height; }
// From the top left of the window.
constexpr auto In(const shell::Places& p, int x, int y, int width, int height) -> ui::Box { return { p.frame.x + x, p.frame.y + y, width, height }; }

constexpr auto Picture = shell::PlacesOf(shell::Side(), true);
static_assert(Same(Picture.frame, { -581, -874, 1162, 1507 }));
static_assert(Same(Picture.title, In(Picture, 91, 64, 972, 71)));
static_assert(Same(Picture.tabRow, In(Picture, 148, 201, 865, 66)));
static_assert(Same(Picture.border, In(Picture, 150, 266, 862, 1112)));
static_assert(Same(Picture.body, In(Picture, 170, 286, 822, 1072)));

constexpr auto Built = shell::PlacesOf(shell::Side(1420), true);
static_assert(Same(Built.frame, { -581, -830, 1162, 1420 }));
static_assert(Same(Built.border, In(Built, 150, 215, 862, 1112)));
static_assert(Same(Built.body, In(Built, 170, 235, 822, 1072)));
// A low one has a lower border.
static_assert(shell::PlacesOf(shell::Side(1130), true).border.height == 1130 - 215 - 88);
// Without tabs the body starts below the stone edge of the pane.
constexpr auto Bare = shell::PlacesOf(shell::Side(1130), false);
static_assert(Same(Bare.body, In(Bare, 170, 169, 822, 853)));

constexpr auto Plain = shell::PlacesOf(shell::Dialog(1805, 747), false);
static_assert(Same(Plain.frame, { -903, -373, 1805, 747 }));
static_assert(Same(Plain.title, In(Plain, 150, 33, 1505, 64)));
static_assert(Same(Plain.body, In(Plain, 86, 113, 1633, 581)));
static_assert(Plain.tabRow.width == 0 && Plain.border.width == 0);

constexpr auto Tabbed = shell::PlacesOf(shell::Dialog(1500, 1500, -80), true);
static_assert(Same(Tabbed.frame, { -750, -830, 1500, 1500 }));
static_assert(Same(Tabbed.tabRow, In(Tabbed, 75, 134, 1350, 66)));
static_assert(Same(Tabbed.border, In(Tabbed, 75, 224, 1350, 1201)));
static_assert(Same(Tabbed.body, In(Tabbed, 95, 244, 1310, 1161)));

constexpr auto Own = shell::PlacesOf(shell::Dialog(1000, 600), false, shell::Padding { 10, 20, 30, 40 });
static_assert(Same(Own.body, In(Own, 10, 20, 960, 540)));

}

static int failures = 0;
#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			std::printf("FAILED line %d: %s\n", __LINE__, #condition); \
			++failures; \
		} \
	} while (false)

static std::vector<std::string>            calls;
static std::map<std::string, WidgetHandle> handles;
static bool                                toggled = false;

static auto NameOf(WidgetHandle handle) -> std::string {
	for (const auto& [name, value] : handles) {
		if (value == handle) return name;
	}
	return "?";
}

static auto Fake() -> D2RL::WidgetService {
	D2RL::WidgetService service {};
	service.serviceSize = sizeof(service);
	service.findWidget  = [](const PluginContext*, WidgetHandle, const char* name, WidgetHandle* handle) noexcept {
		if (!handles.contains(name)) handles[name] = static_cast<WidgetHandle>(handles.size() + 1);
		*handle = handles[name];
		return Result::Success;
	};
	service.setWidgetEventMessage = [](const PluginContext*, WidgetHandle handle, D2RL::Widgets::EventKind, const char* target, const char* command) noexcept {
		calls.push_back("connect " + NameOf(handle) + " " + target + ":" + command);
		return Result::Success;
	};
	service.setWidgetEnabled = [](const PluginContext*, WidgetHandle handle, bool on) noexcept {
		calls.push_back("enabled " + NameOf(handle) + " " + std::to_string(on));
		return Result::Success;
	};
	service.setButtonFrame = [](const PluginContext*, WidgetHandle handle, uint32_t frame) noexcept {
		calls.push_back("frame " + NameOf(handle) + " " + std::to_string(frame));
		return Result::Success;
	};
	service.setWidgetRect = [](const PluginContext*, WidgetHandle handle, const Rect* rect) noexcept {
		calls.push_back("rect " + NameOf(handle) + " " + std::to_string(rect->x) + "," + std::to_string(rect->y));
		return Result::Success;
	};
	service.setText = [](const PluginContext*, WidgetHandle handle, const char* text) noexcept {
		calls.push_back("text " + NameOf(handle) + " " + text);
		return Result::Success;
	};
	service.setWidgetVisible = [](const PluginContext*, WidgetHandle handle, bool on) noexcept {
		if (on) calls.push_back("show " + NameOf(handle));
		return Result::Success;
	};
	service.getToggleState = [](const PluginContext*, WidgetHandle, bool* on) noexcept {
		*on = toggled;
		return Result::Success;
	};
	service.setToggleState = [](const PluginContext*, WidgetHandle, bool on) noexcept {
		toggled = on;
		calls.push_back("toggle " + std::to_string(on));
		return Result::Success;
	};
	return service;
}

static auto Taken() -> std::vector<std::string> { return std::exchange(calls, {}); }
using Calls = std::vector<std::string>;

static void Layouts() {
	const std::string escaped = R"("a\"b\\c\nd\u0001")"; // a raw string inside of the macro does not compile
	CHECK(ui::Quote("a\"b\\c\nd\x01") == escaped);
	CHECK(ui::Quote("Nihlathak's Halls") == "\"Nihlathak's Halls\"");
	CHECK(ui::Number(1.0F) == "1" && ui::Number(0.75F) == "0.75" && ui::Number(1.35F) == "1.35");
	CHECK(ui::Image("A", { 1, -2, 0.5F }, R"(PANEL\x)") == R"({"type":"ImageWidget","name":"A","fields":{"rect":{"x":1,"y":-2,"scale":0.5},"filename":"PANEL\\x"}})");
	CHECK(ui::Container("C", { 1, 2, 3, 4 }, { "{}", "{}" }) == R"({"type":"Widget","name":"C","fields":{"rect":{"x":1,"y":2,"width":3,"height":4}},"children":[{},{}]})");

	const auto button = ui::Button("Apply", "Say \"hi\"", { 10, 20 }).Json();
	for (const char* part : { R"("filename":"FrontEnd\\HD\\Final\\FrontEnd_ButtonMed")", R"("disabledFrame":2)", R"("hoveredFrame":3)", R"("sound":"select")", R"("textString":"Say \"hi\"")", R"("textColor":[0,0,0,0])", R"("scale":1})" }) {
		CHECK(button.find(part) != std::string::npos);
	}
	// The visible label is inside the frame of the art (472 wide), and the widget has its own text for hover.
	CHECK(button.find(R"("name":"ApplyLiveLabel","fields":{"rect":{"x":32,"y":0,"width":408,"height":118})") != std::string::npos);
	CHECK(ui::CloseButton("X", {}).Json().find("acceptsEscKeyEverywhere") != std::string::npos);
	CHECK(ui::CloseButton("X", {}, false).Json().find("acceptsEscKeyEverywhere") == std::string::npos);

	// A square button scales as one unit.
	const auto square = ui::SquareButton("Back", { 100, 100, 2.0F }, ui::BackIcon).Json();
	CHECK(square.find(R"("rect":{"x":134,"y":128,"scale":1.8})") != std::string::npos && square.find(R"({"x":138,"y":122,"width":90,"height":90})") != std::string::npos);
}

static void Tabs(const ui::Ui& gui) {
	ui::ActTabs tabs({ 100, 50 });
	const auto  json = tabs.Json();
	// Five tabs of 173, with the gold border over the unchosen ones and the marker over the label of the chosen one.
	CHECK(json.find("ActTabs_4_173On") != std::string::npos);
	CHECK(json.find("ActTabs_0_173Idle") < json.find("ActTabsBorder") && json.find("ActTabsBorder") < json.find("ActTabs_0_173On"));
	CHECK(json.find("ActTabs_0_173ActiveText") < json.find("ActTabs_0_173Marker"));
	tabs.Bind(gui, 1);
	int act = 1;
	CHECK(tabs.OnCommand(gui, "ActTabs_4_173", act) && act == 5);
	CHECK(!tabs.OnCommand(gui, "ActTabs_5_173", act) && !tabs.OnCommand(gui, "Table", act) && act == 5);
	(void)Taken();
}

static void TabRows(const ui::Ui& gui) {
	ui::TabSprites sprites;
	ui::TabList    tabs("Row", { "A", "B", "C" }, 0, 0, 600);
	const auto     json = tabs.Json(sprites);
	// Every tab starts off the screen, and can be 200, 300 or 600 wide as far as its place allows.
	CHECK(json.find(R"("name":"Row_0_600Idle","fields":{"rect":{"x":10000,)") != std::string::npos);
	CHECK(json.find("Row_1_300Idle") != std::string::npos && json.find("Row_2_200On") != std::string::npos);

	// Before the panel exists, only the state changes, and no widget is asked for.
	ui::TabList early("Early", { "A", "B" }, 0, 0, 600);
	(void)Taken();
	early.SetEnabled({}, 0, false);
	early.SetText({}, 1, "C");
	CHECK(early.Chosen() == 1u && Taken().empty());
	CHECK(early.Json(sprites).find(R"("text":"C")") != std::string::npos);

	handles.clear();
	tabs.Bind(gui, 1);
	const auto has = [](const Calls& list, const char* call) { return std::find(list.begin(), list.end(), call) != list.end(); };
	auto       got = Taken();
	CHECK(has(got, "rect Row_0_200On 0,0") && has(got, "rect Row_1_200Idle 200,0") && has(got, "rect Row_2_200Idle 400,0"));
	CHECK(has(got, "text Row_1_300Text B"));

	CHECK(tabs.OnCommand(gui, "Row_1_200") == 1u && tabs.Chosen() == 1u);
	CHECK(!tabs.OnCommand(gui, "Row_9_200") && !tabs.OnCommand(gui, "Close"));
	got = Taken();
	CHECK(has(got, "rect Row_1_200On 200,0") && has(got, "rect Row_1_200Idle 10200,0") && has(got, "rect Row_0_200Idle 0,0"));

	// A disabled tab is gray, is skipped, and cannot be chosen.
	tabs.SetEnabled(gui, 2, false);
	got = Taken();
	CHECK(has(got, "rect Row_2_200Gray 400,0") && has(got, "rect Row_2_200Idle 10400,0"));
	tabs.Choose(gui, 2);
	CHECK(tabs.Chosen() == 1u);
	CHECK(tabs.Step(gui, 1) && tabs.Chosen() == 0u);
	CHECK(tabs.Step(gui, -1) && tabs.Chosen() == 1u);

	// Hiding the chosen tab chooses a neighbor, and the rest take its room.
	(void)Taken();
	tabs.SetShown(gui, 1, false);
	CHECK(tabs.Chosen() == 0u);
	got = Taken();
	CHECK(has(got, "rect Row_0_300On 0,0") && has(got, "rect Row_2_300Gray 300,0"));
	CHECK(!tabs.Step(gui, 1));

	tabs.SetShown(gui, 0, false);
	CHECK(!tabs.Chosen() && !tabs.Step(gui, 1));
	tabs.SetShown(gui, 1, true);
	CHECK(tabs.Chosen() == 1u);
	// The border of the panel goes over the unchosen tabs and under the chosen one.
	const auto framed = tabs.Json(sprites, { R"({"name":"Border"})" });
	const auto border = framed.find(R"("name":"Border")");
	CHECK(border != std::string::npos && framed.rfind("Idle\"") < border && framed.rfind("Gray\"") < border && framed.find("On\"") > border);

	// Only the page of the chosen tab is on the screen.
	ui::TabList paged("Paged", { "A", "B" }, 0, 0, 600);
	paged.SetPanel({ 0, 65, 600, 300 });
	CHECK(paged.PageJson(1, {}).find(R"("x":10000,"y":65)") != std::string::npos);
	handles.clear();
	paged.Bind(gui, 1);
	got = Taken();
	CHECK(has(got, "rect Paged_0_Page 0,65") && has(got, "rect Paged_1_Page 10000,65"));
	paged.Choose(gui, 1);
	got = Taken();
	CHECK(has(got, "rect Paged_0_Page 10000,65") && has(got, "rect Paged_1_Page 0,65"));
}

// D2RLoader takes a path only once, and two controls of one plugin can need the same art.
static void SharedArt() {
	static std::vector<std::string> paths;
	D2RL::ResourceService           resources {};
	resources.serviceSize      = sizeof(resources);
	resources.registerResource = [](const PluginContext*, const D2RL::Resources::ResourceRegistration* resource, D2RL::Resources::RegistrationHandle*) noexcept {
		if (std::find(paths.begin(), paths.end(), resource->path) != paths.end()) return D2RL::Resources::Result::Conflict;
		paths.push_back(resource->path);
		return D2RL::Resources::Result::Success;
	};
	const auto first = ui::game_art::Register(nullptr, &resources, "plugin", "shared", ui::Bitmap(4, 4));
	CHECK(first == "D2RLoader\\plugin\\shared" && paths.size() == 2);
	CHECK(ui::game_art::Register(nullptr, &resources, "plugin", "shared", ui::Bitmap(4, 4)) == first && paths.size() == 2);
}

static void Buttons(const ui::Ui& gui) {
	ui::Button button("Apply", "Apply", { 10, 20 });
	const auto json = button.Json();
	CHECK(json.find(R"("name":"ApplyLive","fields":{"rect":{"x":10,"y":20,)") != std::string::npos);
	CHECK(json.find(R"("name":"ApplyGray","fields":{"rect":{"x":10010,"y":20,)") != std::string::npos);
	CHECK(json.find(R"("name":"ApplyGrayImage","fields":{"rect":{"x":0,"y":0,"scale":1},"filename":"FrontEnd\\HD\\Final\\FrontEnd_ButtonMed","frame":2})") != std::string::npos);

	button.Bind(gui, 1);
	CHECK(Taken() == Calls({ "connect Apply plugin:Apply" }));
	button.SetEnabled(gui, true);
	CHECK(Taken() == Calls({ "rect ApplyLive 10,20", "rect ApplyStill 10010,20", "rect ApplyGray 10010,20" }));
	button.SetEnabled(gui, true);
	CHECK(Taken().empty()); // no calls without a change

	// A click on Apply disables it while the mouse is still on it. The lit button must leave the screen, because its
	// hovered art can stay.
	button.SetEnabled(gui, false);
	CHECK(Taken() == Calls({ "rect ApplyLive 10010,20", "rect ApplyGray 10,20" }));
	button.SetEnabled(gui, false, false);
	CHECK(Taken().empty());

	// Below an open list, no real button can be there, because it would take the mouse wheel. It must look the same.
	button.SetEnabled(gui, true, false);
	CHECK(Taken() == Calls({ "rect ApplyStill 10,20", "rect ApplyGray 10010,20" }));
	button.SetEnabled(gui, true);
	CHECK(Taken() == Calls({ "rect ApplyLive 10,20", "rect ApplyStill 10010,20" }));
	size_t buttons = 0;
	for (size_t at = json.find("\"ButtonWidget\""); at != std::string::npos; at = json.find("\"ButtonWidget\"", at + 1)) ++buttons;
	CHECK(buttons == 1);

	button.Bind(gui, 1); // D2R made a new widget, so the old state does not count
	(void)Taken();
	button.SetEnabled(gui, false);
	CHECK(Taken() == Calls({ "rect ApplyLive 10010,20", "rect ApplyStill 10010,20", "rect ApplyGray 10,20" }));
}
static void Ranges() {
	// The three kinds in the Options menu: player count, sharpening, and the framerate cap with 0 for unlimited.
	const ui::Range players { 1, 8 };
	const ui::Range sharpening { 0, 100 };
	const ui::Range framerate { 30, 240, 0 };
	for (const auto& range : { players, sharpening, framerate, ui::Range { 1, 99, 0 }, ui::Range { 1, 120, 0 } }) {
		for (int stop = 0; stop <= range.Stops(); ++stop) {
			const int value = range.ValueAt(stop);
			CHECK(range.StopOf(value) == stop);
			CHECK(ui::slider::ValueAt(range, static_cast<float>(ui::slider::HandleX(range, value) + ui::slider::HandleHalf) + 0.5F) == value);
		}
		CHECK(ui::slider::ValueAt(range, -500.0F) == range.min && ui::slider::ValueAt(range, 5000.0F) == range.last.value_or(range.max));
		CHECK(ui::slider::HandleX(range, range.min) == ui::slider::Inset && ui::slider::HandleX(range, range.last.value_or(range.max)) == ui::slider::Inset + ui::slider::Travel);
	}
	CHECK(players.Step(8, 1) == 8 && players.Step(1, -1) == 1 && players.Step(4, 1) == 5);
	CHECK(framerate.Step(240, 1) == 0 && framerate.Step(0, 1) == 0 && framerate.Step(0, -1) == 240 && framerate.Step(30, -1) == 30);
	CHECK(players.StopOf(99) == 7 && players.StopOf(-5) == 0);
	CHECK(ui::slider::HandleX({ 5, 5 }, 5) == ui::slider::Inset); // one stop, no division by zero
	CHECK(!ui::slider::Contains(60.0F) && ui::slider::Contains(70.0F) && ui::slider::Contains(549.0F) && !ui::slider::Contains(552.0F));
}

static void Sliders(const ui::Ui& gui) {
	ui::Slider slider("Cap", { 80, -100 }, { 1, 99, 0 }, [](int value) { return value > 0 ? std::to_string(value) : std::string("Off"); });
	slider.Bind(gui, 1);
	(void)Taken();
	slider.Set(gui, 0);
	CHECK(Taken() == Calls({ "text CapText Off", "rect CapHandle 567,-92" }));
	slider.Set(gui, 0);
	CHECK(Taken().empty());

	int value = 5;
	CHECK(slider.OnCommand("CapUp", value) && value == 6 && slider.OnCommand("CapDown", value) && value == 5);
	CHECK(!slider.OnCommand("Cap", value) && !slider.OnCommand("LengthUp", value) && value == 5);

	// The track is on the screen at half its size. A press outside of it must not start a drag.
	const D2RL::Widgets::ScreenRect track { 1000, 500, 309.5F, 30.5F };
	CHECK(!slider.DragTo(1000 + 150, 400, track, true, value) && value == 5);
	CHECK(!slider.DragTo(1000 + 150, 510, track, false, value) && value == 5);
	CHECK(slider.DragTo(1000 + 35, 510, track, true, value) && value == 1);
	CHECK(slider.DragTo(5000, 900, track, false, value) && value == 0); // a drag continues outside of the track
	CHECK(!slider.DragTo(5000, 900, track, false, value) && value == 0);

	// At a different place and scale, the parts keep their proportions.
	const auto json = ui::Slider("S", { 100, 0, 2.0F }, { 0, 1 }, [](int) { return std::string(); }).Json();
	CHECK(json.find(R"("name":"SUp","fields":{"rect":{"x":1204,"y":16,"scale":2})") != std::string::npos);
	CHECK(json.find("tooltip") == std::string::npos);
	const auto  helped  = ui::Slider("S", {}, { 0, 1 }, [](int) { return std::string(); }, "One\nTwo").Json();
	const char* tooltip = R"("tooltipString":"One\nTwo","tooltipStyle":)";
	int         count   = 0;
	for (size_t at = helped.find(tooltip); at != std::string::npos; at = helped.find(tooltip, at + 1)) ++count;
	CHECK(count == 3); // the track and both arrows
	CHECK(json.find(R"("name":"SHandle","fields":{"rect":{"x":240,"y":16,"width":126,"height":88})") != std::string::npos);
}

static void SmallControls(const ui::Ui& gui) {
	ui::Label label("Status");
	label.Bind(gui, 1);
	label.Set(gui, "");
	label.Set(gui, "a");
	label.Set(gui, "a");
	CHECK(Taken() == Calls({ "text Status ", "text Status a" }));

	ui::Checkbox box("Force", 0, 0);
	box.Bind(gui, 1);
	(void)Taken();
	toggled = true; // D2R changed the box on a click
	box.Set(gui, true);
	CHECK(Taken().empty());
	box.Set(gui, false);
	CHECK(Taken() == Calls({ "toggle 0" }));

	ui::Placeable place("Row", { 5, 6, 7, 8 });
	place.Bind(gui, 1);
	place.Show(gui, false);
	place.Show(gui, false);
	place.Show(gui, true);
	CHECK(Taken() == Calls({ "rect Row 10005,6", "rect Row 5,6" }));
}

static void State() {
	ui::Draft<int> draft;
	draft.Load(3);
	CHECK(!draft.Changed());
	draft.edit = 4;
	CHECK(draft.Changed());
	draft.Discard();
	CHECK(!draft.Changed() && draft.edit == 3);
	draft.edit = 5;
	draft.Apply();
	CHECK(!draft.Changed() && draft.saved == 5);

	ui::Alarm alarm;
	CHECK(!alarm.Fire(100));
	CHECK(alarm.Request(1'000) && !alarm.Request(1'000) && !alarm.Request(2'000)); // one timer is enough
	CHECK(alarm.Request(500));                                                    // an earlier one replaces it
	CHECK(alarm.Fire(490) && !alarm.Fire(1'000));                                 // the replaced timer does nothing
	CHECK(alarm.Request(3'000));
	alarm.Failed();
	CHECK(alarm.Request(3'000) && alarm.Fire(3'000)); // a timer that did not start does not count

	// Many clicks before the same rotation boundary must not start a timer each, because D2RLoader allows 256.
	ui::Alarm busy;
	int       started = 0;
	for (uint64_t click = 0; click < 1'000; ++click) {
		started += busy.Request(click * 100);
		CHECK(busy.Fire(click * 100));
		started += busy.Request(3'600'000 + click % 16); // the clock is not exact
	}
	CHECK(started == 1'000 + 1); // each click has its own timer, which has ended, and one waits for the boundary
}

// Two panels of a plugin in a fake D2R. Each Step() is one UI update.
static bool                       isOpen[3] {}; // by registration handle
static D2RL::Threads::Callback    queued   = nullptr;
static void*                      queuedBy = nullptr;
static D2RL::Panels::RegistrationHandle registered = 0;

static auto Step() -> bool {
	const auto callback = std::exchange(queued, nullptr);
	if (callback != nullptr) callback(nullptr, queuedBy);
	return callback != nullptr;
}

static void Groups(D2RL::WidgetService service) {
	service.findPanel = [](const PluginContext*, const char* name, WidgetHandle* handle) noexcept {
		*handle = 1;
		return std::string(name) == "ConfirmationModal" ? Result::NotFound : Result::Success; // no popup, so the panel must ask
	};
	D2RL::PanelService panels {};
	panels.registerPanel = [](const PluginContext*, const D2RL::Panels::PanelRegistration*, D2RL::Panels::RegistrationHandle* handle) noexcept {
		*handle = ++registered;
		return D2RL::Panels::Result::Success;
	};
	panels.getPanelInfo = [](const PluginContext*, D2RL::Panels::RegistrationHandle handle, D2RL::Panels::PanelInfo* info) noexcept {
		info->presentationState = isOpen[handle] ? D2RL::Panels::PresentationState::Open : D2RL::Panels::PresentationState::Closed;
		return D2RL::Panels::Result::Success;
	};
	panels.openPanel = [](const PluginContext*, D2RL::Panels::RegistrationHandle handle) noexcept {
		isOpen[handle] = true;
		return D2RL::Panels::Result::Success;
	};
	panels.closePanel = [](const PluginContext*, D2RL::Panels::RegistrationHandle handle) noexcept {
		isOpen[handle] = false;
		return D2RL::Panels::Result::Success;
	};
	D2RL::ThreadService threads {};
	threads.runOnUiThread = [](const PluginContext*, D2RL::Threads::Callback callback, void* userData) noexcept {
		queued   = callback;
		queuedBy = userData;
		return D2RL::Threads::Result::Success;
	};
	D2RL::ResourceService resources {};
	resources.registerResource = [](const PluginContext*, const D2RL::Resources::ResourceRegistration* resource, D2RL::Resources::RegistrationHandle* handle) noexcept {
		calls.push_back("register " + std::string(static_cast<const char*>(resource->bytes), static_cast<size_t>(resource->byteCount)));
		*handle = calls.size();
		return D2RL::Resources::Result::Success;
	};
	resources.unregisterResource = [](const PluginContext*, D2RL::Resources::RegistrationHandle) noexcept {
		calls.push_back("unregister");
		return D2RL::Resources::Result::Success;
	};

	bool             changes = false;
	bool             asking  = false;
	int              applied = 0;
	bool             kept    = false;
	int              closed  = 0;
	std::atomic_bool changed = false;
	std::string      layout  = "{}";
	const auto       view    = [&](const char* id) { return ui::PanelView { id, id, id, [&] { return layout; }, [&](WidgetHandle, bool keep) { kept = keep; }, [] {}, {}, [&] { ++closed; } }; };
	ui::PanelGroup   group({ view("Main"), view("List") }, { [&](bool) { return changes; }, [&] { ++applied; changes = false; }, [&](bool) { changes = false; }, [&](bool on) { asking = on; } }, changed);
	const PluginContext context {};
	CHECK(group.Register({ &context, &service, "plugin" }, { &panels, &threads, &resources, nullptr, []() noexcept { return true; } }));
	CHECK(Taken() == Calls({ "register {}", "register {}" }));
	CHECK(group.UpdateLayouts() && Taken().empty()); // the same content
	layout = "{1}";
	CHECK(group.UpdateLayouts() && Taken() == Calls({ "unregister", "register {1}", "unregister", "register {1}" }));
	CHECK(!group.OnCommand("Apply") && !Step()); // nothing runs while all is closed

	CHECK(group.Toggle() && group.IsOpen(0) && !kept);
	CHECK(Step() && Step()); // it runs while it is open
	group.Show(1);
	CHECK(Step() && !group.IsOpen(0) && group.IsOpen(1) && kept);
	CHECK(closed == 1);
	CHECK(Step() && group.Toggle() && Step() && !group.IsOpen(1) && !Step() && closed == 2); // closed, and no more work

	// With changes, a close asks first. The panel stays open until there is an answer.
	(void)group.Toggle();
	changes = true;
	CHECK(group.OnCommand("Close") && Step() && group.IsOpen(0) && asking);
	CHECK(group.OnCommand("PromptApply") && applied == 1 && Step() && !group.IsOpen(0) && !asking);

	// From the second view, the question is in the first one.
	(void)group.Toggle();
	group.Show(1);
	(void)Step();
	changes = true;
	(void)group.OnCommand("Close");
	CHECK(Step() && Step() && group.IsOpen(0) && !group.IsOpen(1) && asking);
	CHECK(group.OnCommand("PromptDiscard") && !changes && applied == 1 && Step() && !group.IsOpen(0));

	// The game closes the panel itself. The changes are not lost: the panel comes back and asks.
	(void)group.Toggle();
	(void)Step();
	changes   = true;
	isOpen[1] = false;
	CHECK(Step() && Step() && group.IsOpen(0) && asking && kept);
}

// The scrollbar of an open list, with the positions that D2R 3.4 uses. One panel unit is half a pixel here.
static std::map<std::string, Rect> local;
static bool                        listOpen = false;

static void Scrollbars(D2RL::WidgetService service) {
	service.findPanel = [](const PluginContext*, const char*, WidgetHandle* handle) noexcept {
		*handle = 900;
		return Result::Success;
	};
	service.getWidgetState = [](const PluginContext*, WidgetHandle, D2RL::Widgets::State* state) noexcept {
		state->visible = listOpen;
		return Result::Success;
	};
	service.getWidgetRect = [](const PluginContext*, WidgetHandle handle, Rect* rect) noexcept {
		*rect = local[NameOf(handle)];
		return Result::Success;
	};
	service.setWidgetRect = [](const PluginContext*, WidgetHandle handle, const Rect* rect) noexcept {
		calls.push_back("rect " + NameOf(handle) + " " + std::to_string(rect->x) + "," + std::to_string(rect->y));
		local[NameOf(handle)] = *rect;
		return Result::Success;
	};
	service.getWidgetScreenRect = [](const PluginContext*, WidgetHandle handle, D2RL::Widgets::ScreenRect* rect) noexcept {
		const Rect& unit = local[NameOf(handle)];
		*rect            = { 100 + unit.x * 0.5F, 200 + unit.y * 0.5F, unit.width * 0.5F, unit.height * 0.5F };
		return Result::Success;
	};
	const PluginContext context {};
	const ui::Ui        gui { &context, &service, "plugin" };
	const Rect          track { 552, 56, 36, 600 }; // 37 units from the right edge of the 625 units
	const Rect          bar { 565, 121, 25, 540 };
	local = { { "Zone", { 0, 0, 625, 56 } }, { "ScrollBarBackground", track }, { "ScrollController", bar } };

	ui::Dropdown zone("Zone", 0, 0, std::vector<std::string>(34, "x"));
	zone.Bind(gui, 1);
	(void)Taken();
	zone.Update(gui);
	CHECK(Taken().empty()); // closed

	listOpen = true;
	zone.Update(gui);
	CHECK(Taken() == Calls({ "rect ScrollBarBackground 589,56", "rect ScrollController 595,86" })); // at the edge, and in the center of the track
	zone.Update(gui);
	CHECK(Taken().empty());

	// Every dropdown of the game shares the list, so it must get its own position back.
	listOpen = false;
	zone.Update(gui);
	CHECK(Taken() == Calls({ "rect ScrollBarBackground 552,56", "rect ScrollController 565,121" }));
	zone.Update(gui);
	zone.Closed(gui);
	CHECK(Taken().empty());

	listOpen = true;
	zone.Update(gui);
	(void)Taken();
	zone.Closed(gui); // the panel closes while the list is open
	CHECK(Taken() == Calls({ "rect ScrollBarBackground 552,56", "rect ScrollController 565,121" }));

	// D2R puts the parts back in every update, for as long as the list is open. The correction must not stop.
	for (int i = 0; i < 500; ++i) {
		local["ScrollBarBackground"] = track;
		local["ScrollController"]    = bar;
		zone.Update(gui);
		CHECK(Taken() == Calls({ "rect ScrollBarBackground 589,56", "rect ScrollController 595,86" }));
	}
	listOpen = false;
	zone.Update(gui);
	(void)Taken();

	// It does not touch the list of a different dropdown or a short list.
	listOpen = true;
	local["ScrollBarBackground"].x = 2'000;
	zone.Update(gui);
	CHECK(Taken().empty());
	local["ScrollBarBackground"] = track;
	zone.Update(gui); // the list was only not ready yet
	CHECK(Taken().size() == 2);
	zone.Closed(gui);
	ui::Dropdown shortList("Zone", 0, 0, std::vector<std::string>(15, "x"));
	shortList.Bind(gui, 1);
	(void)Taken();
	shortList.Update(gui);
	CHECK(Taken().empty());
}

void ScrollPositions() {
	namespace scroll = ui::scroll;
	CHECK(scroll::Max(10, 15) == 0 && scroll::Max(500, 15) == 485);
	CHECK(scroll::ThumbY(0, 485, 700) == 0 && scroll::ThumbY(485, 485, 700) == 700 && scroll::ThumbY(3, 0, 700) == 0);
	CHECK(scroll::FirstAt(-40, 485, 700) == 0 && scroll::FirstAt(350, 100, 700) == 50 && scroll::FirstAt(900, 485, 700) == 485);
	CHECK(scroll::FirstAt(10, 485, 0) == 0);
}

static void Flex() {
	namespace flex = ui::flex;
	// A select at the widths of our panels: at its own size, shrunk, and below the label.
	CHECK(flex::Resolve(1280, 625, 360).variant == flex::Variant::Inline && flex::Resolve(1280, 625, 360).width == 625);
	CHECK(flex::Resolve(815, 625, 360).variant == flex::Variant::Inline && flex::Resolve(815, 625, 360).width == 491);
	CHECK(flex::Resolve(600, 625, 360).variant == flex::Variant::Stacked && flex::Resolve(600, 625, 360).width == 584);
	CHECK(flex::Lines("", 300) == 1 && flex::Lines("Short", 300) == 1 && flex::Lines("@d2r:strVeryLongKeyOfTheStringTable", 100) == 1);
	CHECK(flex::Lines("A long label that has to wrap onto a second line when the panel is narrow", 511) == 3);
	CHECK(flex::Lines("A long label that has to wrap onto a second line when the panel is narrow", 909) == 2);
	CHECK(flex::TextHeight(1, 100) == 100 && flex::TextHeight(3, 100) == 138);
	// Ten wide characters without a space wrap anywhere, and take more room than ten others.
	CHECK(flex::Lines("\u7D4C\u9A13\u5024\u306E\u6E1B\u5C11\u306E\u958B\u59CB", 200) == 2 && flex::Lines("abcdefghi", 200) == 1);
	CHECK(flex::Lines("one\ntwo", 500) == 2);
	CHECK(flex::Lines("abcde fghij", 300) == 1 && flex::Lines("abcde fghij", 300, 34, 54) == 2); // a title is larger

	// The ends of a picture, without scaling.
	ui::Bitmap source(6, 1);
	for (int x = 0; x < 6; ++x) source.At(x, 0)[0] = static_cast<uint8_t>(x);
	const ui::Bitmap cut = ui::CutEnds(source, 6, 3);
	CHECK(cut.width == 3 && cut.At(0, 0)[0] == 0 && cut.At(1, 0)[0] == 4 && cut.At(2, 0)[0] == 5);
	CHECK(ui::CutEnds(source, 6, 7).width == 0 && ui::CutEnds(source, 8, 3).width == 0);
}

static void Forms(D2RL::WidgetService service) {
	namespace form = ui::form;
	static uint32_t selection = 0;
	static int      shown     = 0; // texts that were made visible or hidden
	service.getDropdownSelection = [](const PluginContext*, WidgetHandle, uint32_t* index) noexcept {
		*index = selection;
		return Result::Success;
	};
	service.setDropdownSelection = [](const PluginContext*, WidgetHandle, uint32_t index) noexcept {
		selection = index;
		return Result::Success;
	};
	service.findPanel = [](const PluginContext*, const char*, WidgetHandle*) noexcept { return Result::NotFound; };
	service.setWidgetVisible = [](const PluginContext*, WidgetHandle handle, bool on) noexcept {
		calls.push_back(std::string(on ? "show " : "hide ") + NameOf(handle));
		++shown;
		return Result::Success;
	};
	PluginContext context {};
	const ui::Ui  gui { &context, &service, "plugin" };
	const auto    has = [](const Calls& list, const std::string& call) { return std::find(list.begin(), list.end(), call) != list.end(); };

	static bool on = true, extra = false;
	static int  value = 20, choice = 1, clicks = 0;
	form::Form  page { "F", { 100, 200, 815, 1000 }, {
		form::Section("Title", {
			form::Toggle("On", "Enable", { [] { return on; }, [](bool v) { on = v; } }),
			form::Slider("Extra", "Multiplier", { 10, 40 }, [](int v) { return std::to_string(v); }, { [] { return value; }, [](int v) { value = v; } }).Visible([] { return extra; }),
			form::Select("Pick", "Pick one", { "a", "b" }, { [] { return choice; }, [](int v) { choice = v; } }).Enabled([] { return on; }),
			form::Action("Edit", "Edit the list", "Edit", [] { ++clicks; }),
		}),
		form::Group(2, {
			form::Toggle("Left", "Left", { [] { return on; }, [](bool v) { on = v; } }),
			form::Toggle("Right", "Right", { [] { return on; }, [](bool v) { on = v; } }),
		}),
	} };

	const std::string json = page.Json();
	// Rows are written from the bottom up, and the slider is below its label at this width.
	CHECK(json.find("F_RightRow") < json.find("F_PickRow") && json.find("F_PickRow") < json.find("F_OnRow") && json.find("F_OnRow") < json.find("F_Section0"));
	CHECK(json.find(R"("name":"F_Pick","fields":{"rect":{"x":324,"y":22,"width":491,)") != std::string::npos);
	CHECK(json.find("$StyleSettingsText") != std::string::npos && json.find("PauseMenu\\\\Divider") != std::string::npos);

	handles.clear();
	(void)Taken();
	page.Bind(gui, 1);
	auto got = Taken();
	// The slider is hidden, so the select is where it would be. The head of the first title starts 32 above the form, so
	// that its letters are at the top of the box.
	CHECK(has(got, "rect F_ExtraRow 10100,368") && has(got, "rect F_PickRow 100,368") && has(got, "rect F_EditRow 100,468"));
	CHECK(has(got, "rect F_Section1") == false);
	CHECK(has(got, "show F_PickLabel") && has(got, "hide F_PickLabelOff") && selection == 1);
	CHECK(has(got, "hide F_PickShade") && !has(got, "show F_PickShade"));
	CHECK(page.Height() == 100 * 4 + 24 + 90 - 32);

	// Showing a row moves the ones below it.
	extra = true;
	page.Refresh(gui);
	got = Taken();
	CHECK(has(got, "rect F_ExtraRow 100,368") && has(got, "rect F_PickRow 100,477"));
	CHECK(has(got, "text F_Extra" "Text 20"));

	CHECK(page.OnCommand(gui, "F_ExtraUp") && value == 21);
	selection = 0;
	CHECK(page.OnCommand(gui, "F_Pick") && choice == 0);
	CHECK(page.OnCommand(gui, "F_Edit") && clicks == 1);
	CHECK(!page.OnCommand(gui, "Close") && !page.OnCommand(gui, "F_Nothing"));

	// A click on a checkbox takes its state from the screen, and a disabled row changes nothing.
	(void)Taken();
	toggled = false;
	CHECK(page.OnCommand(gui, "F_On") && !on);
	got = Taken();
	CHECK(has(got, "show F_PickLabelOff") && has(got, "hide F_PickLabel") && has(got, "enabled F_Pick 0") && has(got, "show F_PickShade"));
	selection = 1;
	CHECK(page.OnCommand(gui, "F_Pick") && choice == 0);

	// Lower rows, a text row, a label and a slider range that change, and items that are set late.
	// A form can be a global object, so making one and its layout must not call into the plugin.
	static int asked = 0;
	form::Form quiet { "Q", { 0, 0, 815, 1000 }, { form::Toggle("On", "On", { [] { return on; }, [](bool v) { on = v; } }).Visible([] { ++asked; return false; }) } };
	CHECK(quiet.Json().find("Q_OnRow") != std::string::npos && asked == 0);
	quiet.Bind(gui, 1);
	CHECK(asked > 0 && quiet.Height() == 0);

	// Keys become references in the layout, and the rows are sized for the translated text.
	form::Form words { "W", { 0, 0, 815, 1000 }, { form::Toggle("On", "Label", { [] { return on; }, [](bool v) { on = v; } }) } };
	const int  plain = words.Height();
	words.SetTranslation([](const std::string& key) {
		return key == "Label" ? form::Words { "@p:Label", std::string(30, 'x') + " " + std::string(30, 'x') + " " + std::string(30, 'x') } : form::Words { key, key };
	});
	CHECK(words.Json().find("@p:Label") != std::string::npos && words.Height() > plain);

	static int top = 10;
	form::Form low { "G", { 0, 0, 815, 1000 }, {
		form::Section("Title", {
			form::Text("Note", "A note.").Title([] { return std::string("max ") + std::to_string(top); }),
			form::Slider("Level", "Level", { 1, 10 }, [](int v) { return std::to_string(v); }, { [] { return 1; }, [](int v) { value = v; } })
			    .Limits([] { return ui::Range { 1, top }; })
			    .ValueWidth(300),
			form::Select("Late", "Late", {}, { [] { return 0; }, [](int) {} }),
		}),
	}, { 70, 16 } };
	low.SetItems("Late", { "later" });
	CHECK(low.Json().find("later") != std::string::npos);
	handles.clear();
	(void)Taken();
	low.Bind(gui, 1);
	got = Taken();
	CHECK(has(got, "rect G_NoteRow 0,68") && has(got, "text G_NoteLabel max 10"));
	top = 20;
	value = 0;
	low.Refresh(gui);
	CHECK(low.OnCommand(gui, "G_LevelUp") && value == 2);
	CHECK(low.Height() == 100 + 44 + 109 + 70 - 32);
}

static void ListMath() {
	namespace model = ui::list_model;
	CHECK(model::Slots(690, 76, 6) == 8 && model::Slots(684, 76, 0) == 9 && model::Slots(10, 76, 6) == 1);
	CHECK(model::WheelRows(56) == 2 && model::WheelRows(130) == 1 && model::WheelRows(20) == 5);
	CHECK(model::ItemOf(0, 9, 3, 20) == 3 && model::ItemOf(8, 9, 3, 20) == 11 && !model::ItemOf(9, 9, 0, 20) && !model::ItemOf(2, 9, 0, 2) && !model::ItemOf(-1, 9, 0, 2));
	CHECK(model::ToShow(2, 5, 9) == -3 && model::ToShow(5, 5, 9) == 0 && model::ToShow(13, 5, 9) == 0 && model::ToShow(20, 5, 9) == 7);
	CHECK(model::SlotInPath("LongRow3/LongPick3", "Long") == 3 && model::SlotInPath("Page/LongRow12", "Long") == 12);
	CHECK(!model::SlotInPath("VeryLongRow3/x", "Long") && !model::SlotInPath("LongRows/x", "Long") && !model::SlotInPath("LongRow3x", "Long") && !model::SlotInPath("", "Long"));
	CHECK(model::StickInterval(0.2F) == 0 && model::StickInterval(0.5F) == 200 && model::StickInterval(-1.0F) == 50);

	model::Repeat repeat;
	CHECK(!repeat.Tick(1000));
	repeat.Start(1000);
	CHECK(!repeat.Tick(1399) && repeat.Tick(1400) && !repeat.Tick(1450) && repeat.Tick(1500) && repeat.fired);
	repeat.Stop();
	CHECK(!repeat.Tick(5000));
}

static void Columns() {
	const std::vector<ui::flex::Column> three { { .least = 200 }, { .width = 345 }, { .width = 100 } };
	auto                                cells = ui::flex::Columns(700, three, 10);
	CHECK(cells[0].x == 0 && cells[0].width == 235 && cells[1].x == 245 && cells[2].x == 600 && cells[2].line == 0);

	// Too narrow: the column that can wrap goes to a second line.
	const std::vector<ui::flex::Column> wrap { { .least = 200 }, { .width = 345, .wraps = true }, { .width = 100 } };
	cells = ui::flex::Columns(500, wrap, 10);
	CHECK(cells[0].line == 0 && cells[0].width == 390 && cells[2].x == 400 && cells[1].line == 1 && cells[1].x == 0 && cells[1].width == 345);
	CHECK(ui::flex::Columns(700, {}).empty());
}

static void Lists(D2RL::WidgetService service) {
	// Everything is on the screen at twice its panel units, and only the area of the list is asked for.
	service.getWidgetScreenRect = [](const PluginContext*, WidgetHandle, D2RL::Widgets::ScreenRect* rect) noexcept {
		*rect = { 0, 0, 1630, 1376 };
		return Result::Success;
	};
	const PluginContext context {};
	const ui::Ui        gui { &context, &service, "plugin" };
	const auto          has = [](const Calls& list, const char* call) { return std::find(list.begin(), list.end(), call) != list.end(); };

	ui::List list("L", { 10, 20, 815, 490 }, { .rowHeight = 76, .gap = 6 });
	CHECK(list.Slots() == 6 && list.RowWidth() == 815 - 8 - 36);
	std::vector<std::pair<int, int>> filled;
	list.SetFill([&filled](int slot, int item) { filled.emplace_back(slot, item); });

	const auto json = list.Json([](int slot, const ui::Box& row) -> std::vector<std::string> { return { ui::TextBox("T" + std::to_string(slot), { 0, 0, row.width, row.height }, "") }; }, "Nothing");
	CHECK(json.find("LRow0") != std::string::npos && json.find("LRow5") != std::string::npos && json.find("LRow6") == std::string::npos);
	CHECK(json.find("LRow5") < json.find("LRow0") && json.find("Nothing") != std::string::npos && json.find("LBarUp") != std::string::npos);
	CHECK(!list.IsOpen() && !list.Scroll(1)); // before the panel exists

	handles.clear();
	(void)Taken();
	list.Bind(gui, 1);
	list.SetCount(gui, 2);
	auto got = Taken();
	CHECK(filled.size() == 2 && filled[1] == std::pair(1, 1));
	CHECK(has(got, "rect LRow1 10,102") && has(got, "rect LRow2 10010,184") && has(got, "rect LBarBox 10789,20"));
	CHECK(list.ItemOf(1) == 1 && !list.ItemOf(2));

	list.SetCount(gui, 0);
	got = Taken();
	CHECK(has(got, "rect LEmpty 10,20") && has(got, "rect LRow0 10010,20"));

	filled.clear();
	list.SetCount(gui, 20);
	CHECK(has(Taken(), "rect LBarBox 789,20") && filled.size() == 6);
	filled.clear();
	CHECK(list.OnCommand(gui, "LBarDown") && list.First() == 1 && filled.front() == std::pair(0, 1));
	CHECK(!list.OnCommand(gui, "LPick0"));
	list.EnsureVisible(gui, 15);
	CHECK(list.First() == 10);
	list.SetCount(gui, 8);
	CHECK(list.First() == 2 && list.ItemOf(5) == 7);
	list.ScrollToTop(gui);
	CHECK(list.First() == 0);

	// A wheel notch is one row of 82 units. Down is negative. Outside of the list the game keeps the wheel.
	list.SetCount(gui, 20);
	CHECK(list.Wheel({ 100, 100 }, -1) && list.First() == 1);
	CHECK(list.Wheel({ 100, 100 }, -3) && list.First() == 4);
	CHECK(!list.Wheel({ 2000, 100 }, -1) && list.First() == 4);
	CHECK(list.OnPanel({ 100, 100 }) && !list.OnPanel({ 2000, 100 }));
	// Under a dropdown list the rows stay on the screen. The arrows do nothing, and the wheel still moves them.
	(void)Taken();
	list.SetCovered(true);
	CHECK(!list.IsOpen() && !list.Scroll(1));
	CHECK(list.OnCommand(gui, "LBarDown") && !list.OnCommand(gui, "LPick0") && list.First() == 4);
	CHECK(Taken().empty());
	// Also after the panel saw the press that opened the dropdown list, and not the release.
	list.SetCovered(false);
	const ui::Mouse pressed; // the button is down until the first Update
	(void)list.Frame(gui, pressed);
	CHECK(list.Wheel({ 100, 100 }, -1) && list.First() == 4);
	list.SetCovered(true);
	CHECK(list.Wheel({ 100, 100 }, -1) && list.First() == 5);
	list.SetCovered(false);
	CHECK(list.IsOpen() && list.First() == 5);
	list.Closed();
	CHECK(!list.Wheel({ 100, 100 }, -1) && !list.OnPanel({ 100, 100 }));

	// A scroll area has a scrollbar only if the content is higher.
	ui::ScrollArea area("A", { 0, 0, 700, 500 });
	CHECK(area.ContentWidth() == 700 - 8 - 36);
	const auto high = area.Json({ "{}" }, 900);
	CHECK(high.find("ScrollViewWidget") != std::string::npos && high.find(R"("viewName":"AView")") != std::string::npos && high.find(R"("rowHeight":900)") != std::string::npos);
	CHECK(area.Scrolls());
	// Content that fits is in a plain box: no scroll or clip widgets, every press is for it, and the wheel is not.
	const auto fits = area.Json({ "{}" }, 500);
	CHECK(!area.Scrolls() && fits == ui::Container("AClip", { 0, 0, 700, 500 }, { "{}" }));
	const ui::Mouse still;
	CHECK(area.Contains(gui, still));
	area.Bind(gui, 1);
	CHECK(!area.Contains(D2RL::Widgets::Point { 100, 100 }));
	area.Closed();
}

// A form in a scroll area keeps the width of the area while it fits, and gives up the scrollbar's when it does not.
static void ScrollForms() {
	namespace form = ui::form;
	static bool on = false;
	const auto  make = [](int rows) {
		std::vector<form::Node> nodes;
		for (int i = 0; i < rows; ++i) nodes.push_back(form::Toggle("T" + std::to_string(i), "Enable", { [] { return on; }, [](bool v) { on = v; } }));
		return form::Form("F", { 0, 0, 1, 1 }, std::move(nodes));
	};
	ui::ScrollArea area("A", { 0, 0, 800, 500 });

	auto       low  = make(3);
	const auto fits = area.Json(low);
	CHECK(!area.Scrolls() && low.Height() == 300);
	CHECK(fits.find(R"("name":"F_T0Row","fields":{"rect":{"x":0,"y":0,"width":800,)") != std::string::npos);

	auto       high    = make(8);
	const auto scrolls = area.Json(high);
	CHECK(area.Scrolls() && scrolls.find(R"("rowHeight":800)") != std::string::npos);
	CHECK(scrolls.find(R"("name":"F_T0Row","fields":{"rect":{"x":0,"y":0,"width":756,)") != std::string::npos);

	// A row that only replaces the one before it takes no room, and is off the screen until it is shown.
	auto either = form::Form("E", { 0, 0, 800, 500 }, {
	    form::Toggle("One", "Enable", { [] { return on; }, [](bool v) { on = v; } }).Visible([] { return on; }),
	    form::Toggle("Two", "Enable", { [] { return on; }, [](bool v) { on = v; } }).Visible([] { return !on; }).Alternative(),
	});
	CHECK(either.Height() == 100);
	CHECK(either.Json().find(R"("name":"E_TwoRow","fields":{"rect":{"x":10000,)") != std::string::npos);
}

// A font of 1000 units per em with two letters: "A" 600 wide and "B" 200.
static void Fonts() {
	std::vector<uint8_t> file(12 + 4 * 16);
	const auto put = [&](uint32_t value, int bytes) {
		for (int i = bytes - 1; i >= 0; --i) file.push_back(static_cast<uint8_t>(value >> (8 * i)));
	};
	const char* tags[] { "head", "hhea", "hmtx", "cmap" };
	const auto begin = [&](int table) {
		const size_t record = 12 + 16 * static_cast<size_t>(table), at = file.size();
		std::copy_n(tags[table], 4, file.begin() + static_cast<std::ptrdiff_t>(record));
		for (int i = 0; i < 4; ++i) file[record + 8 + i] = static_cast<uint8_t>(at >> (8 * (3 - i)));
	};
	file[5] = 4; // tables
	begin(0), file.resize(file.size() + 18), put(1000, 2);
	begin(1), file.resize(file.size() + 34), put(3, 2);
	begin(2), put(0, 4), put(600U << 16, 4), put(200U << 16, 4);
	begin(3), put(0, 2), put(1, 2), put(3, 2), put(1, 2), put(12, 4); // one map, at 12
	const uint32_t words[] { 4, 32, 0, 4, 0, 0, 0, 'B', 0xFFFF, 0, 'A', 0xFFFF, static_cast<uint32_t>(1 - 'A') & 0xFFFFU, 1, 0, 0 };
	for (const uint32_t word : words) put(word, 2);

	const ui::FontMetrics font(file);
	CHECK(font.Loaded());
	CHECK(font.Width("AB") > 0.799F && font.Width("AB") < 0.801F);
	CHECK(font.Width("\xE6\x80\xAA") == 1.0F && font.Width("?") == 0.6F); // not in the font
	CHECK(!ui::FontMetrics(std::vector<uint8_t>(40, 7)).Loaded());
}

// design/table: the columns of the two panels keep their places, the sort order, and the header of a table.
static void Tables(D2RL::WidgetService service) {
	namespace table = d2rl_ui::table;
	using table::Align;
	using table::Sort;
	const auto nothing = [](const ui::Box&) { return std::vector<std::string> {}; };

	// TZ Tweaks, 822 wide: rows of 778, the name at 85, the icon 95 left of the level.
	const std::vector<table::Column> zones {
		{ .key = "check", .width = 61, .header = nothing },
		{ .key = "name", .title = "All of Act V", .least = 100 },
		{ .key = "icon", .width = 71 },
		{ .key = "level", .title = "Expected level", .width = 200, .align = Align::Right },
	};
	const auto cells = table::Cells(778, zones, 0, 24);
	CHECK(cells[0].x == 0 && cells[1].x == 85 && cells[2].x == 483 && cells[3].x == 578 && cells[3].width == 200);
	const auto heads = table::Heads(zones, cells, { 0, 280, 0, 270 });
	CHECK(heads[0].title.width == 0);
	CHECK(heads[3].title.x == 483 && heads[3].title.width == 295);              // over the empty icon column
	CHECK(heads[1].title.x == 85 && heads[1].title.width == cells[1].width);    // which the name then cannot have

	// Sortable: the arrows after a left word, and at the end of a right aligned column.
	const std::vector<table::Column> monsters {
		{ .key = "name", .title = "Monster", .least = 300, .sortable = true },
		{ .key = "kills", .title = "Kills", .width = 300, .align = Align::Right, .sortable = true, .firstDescending = true },
	};
	const auto two   = table::Cells(1000, monsters, 10, 24);
	const auto sorts = table::Heads(monsters, two, { 140, 100 }, { 31, 8 });
	CHECK(sorts[0].arrows == 10 + 7 * 20 + 8 && sorts[0].button.width == 7 * 20 + 39 && !sorts[0].cut);
	CHECK(sorts[1].arrows == 990 - 31 && sorts[1].button.x == 990 - 39 - 100 && sorts[1].title.width == 300 - 39);
	const auto longer = table::Heads(monsters, two, { 5000, 100 });
	CHECK(longer[0].cut && longer[0].arrows + 31 == two[0].x + two[0].width);
	CHECK(d2rl_ui::flex::TextWidth("ab\xE6\x80\xAA", 10, 30) == 50);

	std::optional<Sort> sort;
	sort = table::ByTitle(sort, monsters[1]);
	CHECK(sort == (Sort { "kills", true }));
	sort = table::ByTitle(sort, monsters[1]);
	CHECK(sort == (Sort { "kills", false }));
	CHECK(!table::ByTitle(sort, monsters[1]));
	CHECK(table::ByTitle(sort, monsters[0]) == (Sort { "name", false }));
	CHECK(!table::ByArrow(sort, monsters[1], false) && table::ByArrow(sort, monsters[1], true) == (Sort { "kills", true }));

	// The widget: clicks on the header, the arrows, and nothing while a dropdown is over it.
	PluginContext context {};
	const ui::Ui  gui { &context, &service, "plugin" };
	ui::Table     list { "T", { 0, 0, 1044, 600 }, monsters };
	const auto    json = list.Json([](int, const std::vector<ui::Box>&) { return std::vector<std::string> {}; });
	CHECK(json.find(R"("name":"TTitle0")") != std::string::npos && json.find(R"("name":"TSort0Up")") != std::string::npos);
	CHECK(json.find(R"("fontFace":"Formal")") != std::string::npos);
	list.Bind(gui, 1);
	(void)Taken();
	std::optional<Sort> shown;
	CHECK(list.OnSort("TSort1", shown) && shown == (Sort { "kills", true }));
	CHECK(list.OnSort("TSort1Down", shown) && !shown);
	CHECK(list.OnSort("TSort0Up", shown) && shown == (Sort { "name", false }));
	CHECK(!list.OnSort("Close", shown));
	list.SetSort(gui, shown);
	const auto got = Taken();
	CHECK(std::find(got.begin(), got.end(), "frame TSort0Up 3") != got.end() && std::find(got.begin(), got.end(), "frame TSort1Down 2") != got.end());
	list.Rows().SetCovered(true);
	CHECK(!list.OnSort("TSort1", shown) && shown == (Sort { "name", false }));
}

int main() {
	auto          service = Fake();
	PluginContext context {};
	const ui::Ui  gui { &context, &service, "plugin" };
	Layouts();
	Tabs(gui);
	TabRows(gui);
	SharedArt();
	Buttons(gui);
	Ranges();
	Sliders(gui);
	SmallControls(gui);
	State();
	ScrollPositions();
	Groups(service);
	Scrollbars(service);
	Flex();
	Forms(service);
	ListMath();
	Columns();
	Lists(service);
	ScrollForms();
	Tables(service);
	Fonts();

	// The popup calls the game by address, so an unknown D2RLoader version must never reach that call.
	ui::ConfirmPopup popup(nullptr);
	for (const uint32_t version : { 0x000000U, 0x010401U, 0x010403U, 0x010500U }) {
		context.loaderVersionNumber = version;
		CHECK(!ui::ConfirmPopup::IsVerified(version) && !popup.ShowSettingsChanged(gui, "a", "b"));
	}

	std::printf(failures == 0 ? "All tests passed.\n" : "%d checks failed.\n", failures);
	return failures == 0 ? 0 : 1;
}
