// Reads the fields of a JSON file and remembers the first one that does not fit, with its full path. The code that reads
// a file is then also the check of its format:
//
//   json::Document document(text);
//   for (const auto& zone : document.Root().Get("zones").Items()) Add(zone.Get("id").Text());
//   if (!document.Problem().empty()) ... // for example "zones[3].id is missing"
//
// After a problem, everything reads as empty or 0, so check Problem() at the end and before you use the values.
#pragma once

#include "json.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace d2rl_data::json {

// A place in a Document. It must not live longer than the document.
class Field {
public:
	Field(const Value* value, std::string path, std::string* problem) : value_(value), path_(std::move(path)), problem_(problem) {}

	auto Has(std::string_view name) const -> bool { return value_ != nullptr && value_->Get(name) != nullptr; }

	// A field that must be there. Ask Has() first if it is optional.
	auto Get(std::string_view name) const -> Field {
		Field field(value_ != nullptr ? value_->Get(name) : nullptr, path_.empty() ? std::string(name) : path_ + "." + std::string(name), problem_);
		if (value_ != nullptr && field.value_ == nullptr) field.Reject("is missing");
		return field;
	}

	auto Int() const -> int {
		const auto number = value_ != nullptr ? value_->Int() : std::nullopt;
		if (value_ != nullptr && !number) Reject("is not a whole number");
		return number.value_or(0);
	}

	auto Text() const -> std::string {
		if (!Is(Value::Kind::String, "is not text")) return {};
		return value_->text;
	}

	auto Items() const -> std::vector<Field> {
		std::vector<Field> items;
		if (!Is(Value::Kind::Array, "is not a list")) return items;
		for (size_t i = 0; i < value_->items.size(); ++i) items.emplace_back(&value_->items[i], path_ + "[" + std::to_string(i) + "]", problem_);
		return items;
	}

	// Reports a value that the plugin cannot use, for example Reject("is below 1").
	void Reject(std::string_view why) const {
		if (problem_->empty()) *problem_ = path_ + " " + std::string(why);
	}

private:
	auto Is(Value::Kind kind, std::string_view why) const -> bool {
		if (value_ == nullptr) return false;
		if (value_->kind != kind) Reject(why);
		return value_->kind == kind;
	}

	const Value* value_; // null after a problem
	std::string  path_;
	std::string* problem_;
};

class Document {
public:
	explicit Document(std::string_view text) : root_(Parse(text)) {
		if (!root_) problem_ = "it is not valid JSON";
	}
	Document(const Document&)                    = delete;
	auto operator=(const Document&) -> Document& = delete;

	auto Root() -> Field { return { root_ ? &*root_ : nullptr, "", &problem_ }; }
	auto Problem() const -> const std::string& { return problem_; }

private:
	std::optional<Value> root_;
	std::string          problem_;
};

}
