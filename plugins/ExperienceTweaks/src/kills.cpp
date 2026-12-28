#include "kills.hpp"

#include "app.hpp"

#include <algorithm>
#include <string>
#include <unordered_map>

namespace kills {

namespace {

// Rows of ItemStatCost.txt.
constexpr uint32_t LevelStat      = 12;
constexpr uint32_t ExperienceStat = 13;

// A monster can be killed again after a resurrection. Then its XP is already changed, so this keeps the XP that the
// game gave it. Only the game thread uses it.
struct Changed {
	int32_t base;
	int32_t written;
};
std::unordered_map<D2RL::UnitHandle, Changed> Monsters;
constexpr size_t                              MostMonsters = 8192;

// An integer of a row of the Experience table.
auto ReadColumn(const D2RL::PluginContext* context, D2RL::DataTables::Bank bank, uint32_t index, const char* name) -> std::optional<int32_t> {
	using D2RL::DataTables::Result;
	using D2RL::DataTables::TableId;
	D2RL::DataTables::RowView    row {};
	D2RL::DataTables::ColumnInfo column {};
	row.structSize    = D2RL::DataTables::RowViewSize;
	column.structSize = D2RL::DataTables::ColumnInfoSize;
	if (app::Tables->getRow(context, bank, TableId::Experience, index, &row) != Result::Success) return std::nullopt;
	if (app::Tables->getColumnInfo(context, TableId::Experience, name, &column) != Result::Success) return std::nullopt;
	D2RL::DataTables::ColumnValue value {};
	value.structSize = D2RL::DataTables::ColumnValueSize;
	value.type       = column.type;
	if (app::Tables->readColumn(context, &row, &column, &value) != Result::Success) return std::nullopt;
	return static_cast<int32_t>(value.integer);
}

// Where the levels are in the Experience table. The game can keep the MaxLvl row, which is then first and has the max
// level in the class columns. The row of level 0 has 0 there.
struct Levels {
	uint32_t first; // the row of level 0
	int      max;
};

auto ReadLevels(const D2RL::PluginContext* context, D2RL::DataTables::Bank bank) -> std::optional<Levels> {
	D2RL::DataTables::TableView table {};
	table.structSize = D2RL::DataTables::TableViewSize;
	if (app::Tables->getTable(context, bank, D2RL::DataTables::TableId::Experience, &table) != D2RL::DataTables::Result::Success || table.rowCount < 3) return std::nullopt;
	const int  rows  = static_cast<int>(table.rowCount);
	const auto first = ReadColumn(context, bank, 0, "Amazon");
	if (!first) return std::nullopt;
	if (*first > 1 && *first <= rows - 2) return Levels { 1, *first };
	return Levels { 0, rows - 1 };
}

auto ReadStat(const D2RL::PluginContext* context, D2RL::UnitHandle unit, uint32_t stat) -> std::optional<int32_t> {
	int32_t value = 0;
	if (app::Stats->readStat(context, unit, stat, 0, D2RL::Stats::ValueKind::Base, &value) != D2RL::Stats::Result::Success) return std::nullopt;
	return value;
}

auto TypeOf(const D2RL::PluginContext* context, D2RL::UnitHandle unit) -> std::optional<D2RL::Lifecycle::UnitType> {
	D2RL::Units::UnitInfo info {};
	info.structSize = D2RL::Units::UnitInfoSize;
	if (unit == D2RL::InvalidUnitHandle || app::Units->getUnitInfo(context, unit, &info) != D2RL::Units::Result::Success) return std::nullopt;
	return info.identity.type;
}

// The player whose level counts: the one with the kill credit, else the local one.
auto PlayerOf(const D2RL::PluginContext* context, D2RL::UnitHandle credit) -> D2RL::UnitHandle {
	if (TypeOf(context, credit) == D2RL::Lifecycle::UnitType::Player) return credit;
	D2RL::UnitHandle local = D2RL::InvalidUnitHandle;
	if (app::Units->getLocalPlayer(context, &local) != D2RL::Units::Result::Success) return D2RL::InvalidUnitHandle;
	return local;
}

void __cdecl OnKilled(const D2RL::PluginContext* context, const D2RL::Combat::UnitKilledEvent* event, void*) noexcept {
	const auto cfg = app::ReadSettings();
	const auto had = Monsters.find(event->unit);
	// With vanilla settings a changed monster must still get its own XP back.
	if (cfg.IsVanilla() && !cfg.logKills && had == Monsters.end()) return;
	if (TypeOf(context, event->unit) != D2RL::Lifecycle::UnitType::Monster) return;

	const auto player = PlayerOf(context, event->credit);
	if (player == D2RL::InvalidUnitHandle) return;
	const auto current      = ReadStat(context, event->unit, ExperienceStat);
	const auto monsterLevel = ReadStat(context, event->unit, LevelStat);
	const auto playerLevel  = ReadStat(context, player, LevelStat);
	if (!current || !monsterLevel || !playerLevel || *current <= 0) return;
	const int32_t base = had != Monsters.end() && had->second.written == *current ? had->second.base : *current;

	D2RL::DataTables::Bank bank = D2RL::DataTables::Bank::Rotw;
	(void)app::Tables->getUnitBank(context, player, &bank);
	const auto ratio = VanillaRatio(context, bank, *playerLevel);

	const xp::Kill kill { .playerLevel = *playerLevel, .monsterLevel = *monsterLevel, .vanillaRatio = ratio.value_or(0.0), .maxLevel = MaxLevel(context, bank) };
	const double   factor = xp::Factor(cfg.extraTenths, cfg.shape, cfg.gaps, kill);
	const int32_t  wanted = xp::Scale(base, factor);

	auto result = D2RL::Stats::Result::Success;
	if (wanted != *current) result = app::Stats->setStat(context, event->unit, ExperienceStat, 0, wanted);
	if (result == D2RL::Stats::Result::Success) {
		if (Monsters.size() >= MostMonsters) Monsters.clear();
		Monsters.insert_or_assign(event->unit, Changed { base, wanted });
	}

	if (cfg.logKills) {
		// The player's XP is from before this kill, so two lines show what the first kill gave.
		const auto total = ReadStat(context, player, ExperienceStat);
		context->LogInfo(("XP kill: player level " + std::to_string(*playerLevel) + ", monster level " + std::to_string(*monsterLevel) + ", monster XP " + std::to_string(base) + " -> " + std::to_string(wanted) + " (x" + std::to_string(factor)
		                  + "), table " + (ratio ? std::to_string(*ratio) : std::string("unknown")) + ", set result " + std::to_string(static_cast<uint32_t>(result)) + ", player XP before " + std::to_string(static_cast<uint32_t>(total.value_or(0))))
		                     .c_str());
	}
}

}

auto VanillaRatio(const D2RL::PluginContext* context, D2RL::DataTables::Bank bank, int level) -> std::optional<double> {
	const auto levels = ReadLevels(context, bank);
	if (!levels) return std::nullopt;
	const auto value = ReadColumn(context, bank, levels->first + static_cast<uint32_t>(std::clamp(level, 0, levels->max)), "ExpRatio");
	if (!value || *value <= 0) return std::nullopt;
	return static_cast<double>(*value) / 1024.0;
}

auto MaxLevel(const D2RL::PluginContext* context, D2RL::DataTables::Bank bank) -> int {
	const auto levels = ReadLevels(context, bank);
	return levels ? levels->max : xp::DefaultMaxLevel;
}

auto Register(const D2RL::PluginContext* context) -> bool {
	D2RL::Combat::UnitKilledListener listener {};
	listener.structSize = D2RL::Combat::UnitKilledListenerSize;
	listener.callback   = OnKilled;
	D2RL::Combat::ListenerHandle handle {};
	return app::Combat->registerUnitKilledListener(context, &listener, &handle) == D2RL::Combat::Result::Success;
}

}
