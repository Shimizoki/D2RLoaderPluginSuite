// The compiled treasure classes, as build 95032 has them in memory (the layout of DropTweaks), to roll one
// without "no drop". No game or SDK dependencies.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace kc::treasure {

// One item or class in a treasure class.
struct Entry {
	int32_t  startClassic;
	int32_t  start; // the sum of the weights before this one
	int32_t  id;    // of a class: its row
	uint32_t flags;
	uint8_t  unknown[16];
};
static_assert(sizeof(Entry) == 0x20);
inline constexpr uint32_t EntryIsClass = 4;

struct Class {
	uint8_t      unknown1[0x10];
	int32_t      totalClassic;
	int32_t      total;
	int32_t      picks;
	int32_t      noDrop;
	uint8_t      unknown2[0x18];
	const Entry* entries;
	uint64_t     entryCount;
	uint8_t      unknown3[0x108];
};
static_assert(sizeof(Class) == 0x150 && offsetof(Class, noDrop) == 0x1C && offsetof(Class, entries) == 0x38);

// False if the row cannot be what the struct says.
inline auto Plausible(const Class& row) -> bool {
	return row.noDrop >= 0 && row.total >= 0 && row.entryCount <= 4096 && (row.entryCount == 0 || (row.entries != nullptr && row.entries[0].start == 0));
}

// Sets "no drop" to zero in a class and in every class it leads to, and puts it back at the end of the scope.
class WithoutNoDrop {
public:
	WithoutNoDrop(std::span<Class> rows, uint32_t root) : rows_(rows) {
		std::vector<bool>     seen(rows.size());
		std::vector<uint32_t> open { root };
		while (!open.empty()) {
			const uint32_t index = open.back();
			open.pop_back();
			if (index >= rows.size() || seen[index]) continue;
			seen[index]  = true;
			auto& row    = rows[index];
			if (!Plausible(row)) continue;
			++classes_;
			if (row.noDrop != 0) {
				removed_.push_back({ index, row.noDrop });
				row.noDrop = 0;
			}
			for (uint64_t i = 0; i < row.entryCount; ++i) {
				const auto& entry = row.entries[i];
				if ((entry.flags & EntryIsClass) != 0 && entry.id > 0) open.push_back(static_cast<uint32_t>(entry.id));
			}
		}
	}

	~WithoutNoDrop() {
		for (const auto& [index, noDrop] : removed_) rows_[index].noDrop = noDrop;
	}

	WithoutNoDrop(const WithoutNoDrop&)                    = delete;
	auto operator=(const WithoutNoDrop&) -> WithoutNoDrop& = delete;

	auto Classes() const -> size_t { return classes_; }
	auto Changed() const -> size_t { return removed_.size(); }

private:
	struct Removed {
		uint32_t index;
		int32_t  noDrop;
	};

	std::span<Class>     rows_;
	std::vector<Removed> removed_;
	size_t               classes_ = 0;
};

}
