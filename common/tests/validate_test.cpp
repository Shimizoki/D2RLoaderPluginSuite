// Tests d2rl_data and d2rl_validate with a fake D2RLoader.
#include <d2rl_data/json_fields.hpp>
#include <d2rl_data/table.hpp>
#include <d2rl_validate/validate.hpp>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace data = d2rl_data;
namespace validate = d2rl_validate;
using D2RL::PluginContext;

static int failures = 0;
#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			std::printf("FAILED line %d: %s\n", __LINE__, #condition); \
			++failures; \
		} \
	} while (false)

static std::vector<std::string>           errors;
static std::vector<std::string>           warnings;
static std::map<std::string, std::string> files;
static std::vector<std::string>           opened; // by file handle - 1
static size_t                             closed      = 0;
static bool                               playing     = false;
static bool                               oldThreads  = false;
static D2RL::Threads::Callback            queued      = nullptr;
static void*                              queuedBy    = nullptr;
static D2RL::Lifecycle::DataTablesLoadedListener tables {};

static D2RL::LifecycleService Lifecycle {};
static D2RL::ThreadService    Threads {};
static D2RL::ResourceService  Resources {};

static void Fakes() {
	Lifecycle.serviceSize = sizeof(Lifecycle);
	Threads.serviceSize   = sizeof(Threads);
	Resources.serviceSize = sizeof(Resources);
	Lifecycle.serviceVersion = D2RL::LifecycleService::AbiVersion;
	Threads.serviceVersion   = D2RL::ThreadService::AbiVersion;
	Resources.serviceVersion = D2RL::ResourceService::AbiVersion;

	Lifecycle.registerDataTablesLoadedListener = [](const PluginContext*, const D2RL::Lifecycle::DataTablesLoadedListener* listener, D2RL::Lifecycle::ListenerHandle*) noexcept {
		tables = *listener;
		return D2RL::Lifecycle::Result::Success;
	};
	Threads.runOnUiThread = [](const PluginContext*, D2RL::Threads::Callback callback, void* userData) noexcept {
		queued   = callback;
		queuedBy = userData;
		return D2RL::Threads::Result::Success;
	};
	using D2RL::Resources::Result;
	Resources.openGameFile = [](const PluginContext*, const char* path, D2RL::Resources::GameFileHandle* file) noexcept {
		if (!files.contains(path)) return Result::NotFound;
		opened.emplace_back(path);
		*file = opened.size();
		return Result::Success;
	};
	Resources.getGameFileSize = [](const PluginContext*, D2RL::Resources::GameFileHandle file, uint64_t* size) noexcept {
		*size = files[opened[static_cast<size_t>(file) - 1]].size();
		return Result::Success;
	};
	Resources.readGameFile = [](const PluginContext*, D2RL::Resources::GameFileHandle file, uint64_t offset, void* buffer, uint32_t size, uint32_t* read) noexcept {
		const auto& text = files[opened[static_cast<size_t>(file) - 1]];
		*read            = std::min(size, 3U); // the service can return less than the plugin asked for
		std::memcpy(buffer, text.data() + offset, *read);
		return Result::Success;
	};
	Resources.closeGameFile = [](const PluginContext*, D2RL::Resources::GameFileHandle) noexcept {
		++closed;
		return Result::Success;
	};
}

static auto Query(const PluginContext*, D2RL::ServiceId id, uint32_t, const void** service) noexcept -> D2RL::ServiceQueryResult {
	*service = nullptr;
	if (id == D2RL::ServiceId::Lifecycle) *service = &Lifecycle;
	if (id == D2RL::ServiceId::Resource) *service = &Resources;
	if (id == D2RL::ServiceId::Thread) *service = &Threads;
	return *service != nullptr ? D2RL::ServiceQueryResult::Success : D2RL::ServiceQueryResult::Unavailable;
}

static void LoadTables(const PluginContext& context) {
	const D2RL::Lifecycle::DataTablesLoadedEvent event {};
	tables.callback(&context, &event, tables.userData);
	if (const auto callback = std::exchange(queued, nullptr)) callback(&context, queuedBy);
}

static void Fields() {
	const auto problem = [](const char* text) {
		data::json::Document document(text);
		for (const auto& zone : document.Root().Get("zones").Items()) {
			(void)zone.Get("id").Text();
			if (zone.Has("size")) (void)zone.Get("size").Int();
		}
		return document.Problem();
	};
	CHECK(problem(R"({"zones":[{"id":"a"},{"id":"b","size":3}]})").empty());
	CHECK(problem(R"({"zones":[{"id":"a"},{"size":3}]})") == "zones[1].id is missing");
	CHECK(problem(R"({"zones":[{"id":1},{"size":3}]})") == "zones[0].id is not text"); // the first one
	CHECK(problem(R"({"zones":[{"id":"a","size":1.5}]})") == "zones[0].size is not a whole number");
	CHECK(problem(R"({"zones":{}})") == "zones is not a list");
	CHECK(problem(R"({})") == "zones is missing" && problem(R"([])") == "zones is missing");
	CHECK(problem("{") == "it is not valid JSON");

	data::Table table("Name\tId\r\nx\t5\r\ny\t\r\nz");
	const auto  id = table.Column("Id");
	CHECK(table.Problem().empty() && table.RowCount() == 3 && table.Text(1, 0) == "y");
	CHECK(table.Int(0, id) == 5 && !table.Int(1, id) && !table.Int(2, id));
	(void)table.Column("Level");
	CHECK(table.Problem() == "the column Level is missing" && !table.Int(0, table.Column("Level")));
	CHECK(data::Table("").RowCount() == 0);
}

static void Loads(const PluginContext& context) {
	const D2RL::ThreadService*   threads = nullptr;
	const D2RL::ResourceService* resources = nullptr;
	const D2RL::InputService*    input = nullptr;
	const D2RL::UnitService*     units = nullptr;
	int(__stdcall* function)() = nullptr;
	{
		validate::Plugin check("Test");
		check.Service(&context, threads, validate::ThreadFields, "thread service");
		check.Service(&context, resources, validate::ResourceFields, "resource service");
		check.Export(function, "kernel32.dll", "GetCurrentProcessId");
		CHECK(threads == &Threads && resources == &Resources && function != nullptr && check.Passed(&context) && errors.empty());
		check.OptionalService(&context, units, D2RL::UnitServiceRequiredSize, "No levels.");
		CHECK(units == nullptr && check.Passed(&context) && std::exchange(warnings, {}) == std::vector<std::string>({ "No levels." }));
	}
	// The log has everything that is missing: an old service, no service, and an export.
	validate::Plugin check("Test");
	Threads.serviceSize = validate::ThreadFields - 1;
	check.Service(&context, threads, validate::ThreadFields, "thread service");
	Threads.serviceSize = sizeof(Threads);
	check.Service(&context, input, D2RL::InputServiceRequiredSize, "input service");
	check.Export(function, "kernel32.dll", "NoSuchFunction");
	check.Require(false, "something else");
	CHECK(threads == nullptr && input == nullptr && function == nullptr && !check.Passed(&context));
	const auto logged = std::exchange(errors, {});
	CHECK(logged.size() == 1 && logged[0].find("Missing: thread service, input service, NoSuchFunction, something else.") != std::string::npos);
}

static void Files(const PluginContext& context) {
	validate::Plugin check("Test");
	int              done = 0;
	std::string      seen;
	check.File("data/a.json", [&](const std::string& text) { seen = text; return text == "new" ? std::string("x is missing") : std::string(); });
	check.OptionalFile("data/b.txt", [](const std::string&) { return std::string(); }, "No names.");
	CHECK(check.Ok());
	CHECK(check.Watch(&context, { &Lifecycle, &Threads, &Resources }, []() noexcept { return playing; }, [&](const PluginContext*) { ++done; }));
	CHECK(!check.Ok() && !check.Problem().empty() && done == 0); // not known yet, so the plugin must wait

	files = { { "data/a.json", "a longer text" } };
	LoadTables(context);
	CHECK(check.Ok() && check.Problem().empty() && done == 1 && seen == "a longer text" && errors.empty());
	CHECK(std::exchange(warnings, {}) == std::vector<std::string>({ "Could not read b.txt. No names." }));
	LoadTables(context);
	CHECK(done == 1 && warnings.empty()); // nothing changed

	// A different format. During a game, the data must not change.
	files["data/a.json"] = "new";
	playing              = true;
	LoadTables(context);
	CHECK(check.Ok() && done == 1);
	playing = false;
	LoadTables(context);
	CHECK(!check.Ok() && done == 2 && check.Problem() == "Out of date: a.json has a new format, x is missing." && std::exchange(errors, {}).size() == 1);

	files.erase("data/a.json");
	LoadTables(context);
	CHECK(!check.Ok() && check.Problem() == "Could not read a.json." && done == 3);
	files["data/a.json"] = "";
	LoadTables(context);
	CHECK(check.Ok() && check.Problem().empty() && seen.empty());
	errors.clear();
	warnings.clear();
	CHECK(closed == opened.size());

	// The plugin's own problem stays, also after a good check of the files.
	check.Fail(&context, "the packet has a new format");
	check.Fail(&context, "a later problem");
	files["data/a.json"] = "good";
	LoadTables(context);
	CHECK(!check.Ok() && check.Problem() == "Out of date: the packet has a new format." && errors.size() == 1);
}

int main() {
	Fakes();
	D2RL::PluginApi api {};
	api.apiSize      = sizeof(api);
	api.queryService = Query;
	api.logError     = [](const PluginContext*, const char* text) noexcept { errors.emplace_back(text); };
	api.logWarn      = [](const PluginContext*, const char* text) noexcept { warnings.emplace_back(text); };
	PluginContext context {};
	context.contextSize = sizeof(context);
	context.api         = &api;

	Fields();
	Loads(context);
	Files(context);
	std::printf(failures == 0 ? "All tests passed.\n" : "%d checks failed.\n", failures);
	return failures == 0 ? 0 : 1;
}
