#include "catalog.hpp"

#include "clutter.hpp"
#include "report.hpp"

#include <cstring>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace catalog {

namespace {

using namespace D2RL::DataTables;

const D2RL::DataTableService* Tables = nullptr;

// Of a compiled row of Items. D2RLoader gives no columns for this table, so these are offsets of build 95032. The row of
// gold must have the type "gold", else they are not right and nothing gets a row.
constexpr uint32_t ItemRowSize = 0x1C0;
constexpr size_t   ItemCode    = 0x80;
constexpr size_t   ItemType    = 0x12E; // int16, a row of ItemTypes

std::mutex                                   Lock;
std::unordered_map<std::string, types::Kind> Kinds;

struct Column {
	const D2RL::PluginContext* context;
	TableId                    table;
	ColumnInfo                 info { .structSize = ColumnInfoSize };
	bool                       found = false;

	// The second name is for a table that spells it with a capital.
	Column(const D2RL::PluginContext* context, TableId table, const char* name, const char* other = nullptr) : context(context), table(table) {
		found = Tables->getColumnInfo(context, table, name, &info) == Result::Success;
		if (!found && other != nullptr) found = Tables->getColumnInfo(context, table, other, &info) == Result::Success;
	}

	auto Read(const RowView& row) const -> std::optional<ColumnValue> {
		ColumnValue value { .structSize = ColumnValueSize, .type = info.type };
		if (!found || Tables->readColumn(context, &row, &info, &value) != Result::Success) return std::nullopt;
		return value;
	}
};

auto Row(const D2RL::PluginContext* context, Bank bank, TableId table, uint32_t index) -> std::optional<RowView> {
	RowView row { .structSize = RowViewSize };
	if (Tables->getRow(context, bank, table, index, &row) != Result::Success) return std::nullopt;
	return row;
}

auto RowCount(const D2RL::PluginContext* context, Bank bank, TableId table) -> uint32_t {
	TableView view { .structSize = TableViewSize };
	return Tables->getTable(context, bank, table, &view) == Result::Success ? view.rowCount : 0;
}

// Adds the items of one bank. A code is the same item in all of them. False if the rows are not as expected.
auto Read(const D2RL::PluginContext* context, Bank bank, std::unordered_map<std::string, types::Kind>& kinds) -> bool {
	const Column typeCode(context, TableId::ItemTypes, "code", "Code");
	const Column equiv1(context, TableId::ItemTypes, "equiv1", "Equiv1");
	const Column equiv2(context, TableId::ItemTypes, "equiv2", "Equiv2");

	std::vector<types::Type> all(RowCount(context, bank, TableId::ItemTypes));
	for (uint32_t i = 0; i < all.size(); ++i) {
		const auto row = Row(context, bank, TableId::ItemTypes, i);
		if (!row) continue;
		if (const auto value = typeCode.Read(*row)) all[i].code = clutter::CodeText(value->code);
		if (const auto value = equiv1.Read(*row); value && value->integer > 0) all[i].equiv1 = static_cast<int>(value->integer);
		if (const auto value = equiv2.Read(*row); value && value->integer > 0) all[i].equiv2 = static_cast<int>(value->integer);
	}

	std::unordered_map<std::string, types::Kind> found;
	bool                                         gold  = false;
	const auto                                   items = RowCount(context, bank, TableId::Items);
	for (uint32_t i = 0; i < items; ++i) {
		const auto row = Row(context, bank, TableId::Items, i);
		if (!row || row->row == nullptr || row->rowSize != ItemRowSize) continue;
		uint32_t    code = 0;
		int16_t     type = 0;
		const auto* data = static_cast<const uint8_t*>(row->row);
		std::memcpy(&code, data + ItemCode, sizeof(code));
		std::memcpy(&type, data + ItemType, sizeof(type));
		const auto text = clutter::CodeText(code);
		if (text == "gld") gold = type >= 0 && static_cast<size_t>(type) < all.size() && all[static_cast<size_t>(type)].code == "gold";
		if (const auto kind = types::Classify(all, type)) found.insert_or_assign(text, *kind);
	}
	if (gold) kinds.merge(found);
	return gold;
}

void __cdecl OnLoaded(const D2RL::PluginContext* context, const D2RL::Lifecycle::DataTablesLoadedEvent*, void*) noexcept {
	std::unordered_map<std::string, types::Kind> kinds;
	for (const auto bank : { Bank::Classic, Bank::Lod, Bank::Rotw }) {
		if (!Read(context, bank, kinds)) report::Line("TYPES\tbank=" + std::to_string(static_cast<uint32_t>(bank)) + "\titems not as expected");
	}

	std::array<int, types::Count> counts {};
	for (const auto& [code, kind] : kinds) ++counts[kind];
	std::string text = "Drop Tweaks item types:";
	for (size_t i = 0; i < types::Count; ++i) text += std::string(" ") + types::Keys[i] + "=" + std::to_string(counts[i]);
	context->LogInfo(text.c_str());
	report::Line("TYPES\tcounted\t" + text);
	if (kinds.empty()) context->LogWarn("Drop Tweaks could not read the item types, so the Types tab does nothing.");

	const std::scoped_lock lock(Lock);
	Kinds = std::move(kinds);
}

}

auto Register(const D2RL::PluginContext* context, const D2RL::DataTableService* tables, const D2RL::LifecycleService* lifecycle) -> bool {
	Tables = tables;
	const D2RL::Lifecycle::DataTablesLoadedListener listener { .structSize = D2RL::Lifecycle::DataTablesLoadedListenerSize, .callback = OnLoaded };
	D2RL::Lifecycle::ListenerHandle handle {};
	return lifecycle->registerDataTablesLoadedListener(context, &listener, &handle) == D2RL::Lifecycle::Result::Success;
}

auto KindOf(const std::string& code) -> std::optional<types::Kind> {
	const std::scoped_lock lock(Lock);
	const auto             found = Kinds.find(code);
	if (found == Kinds.end()) return std::nullopt;
	return found->second;
}

auto Ready() -> bool {
	const std::scoped_lock lock(Lock);
	return !Kinds.empty();
}

}
