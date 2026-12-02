#pragma once
// caramel/pennant/drivers/database.hpp — Database-backed feature flag driver
//
// Stores feature values in a "features" table with columns:
//   name TEXT, scope_type TEXT, scope_id TEXT, value TEXT, created_at TEXT
//
// The value column stores a JSON-like serialization:
//   "null", "true", "false", "<int>", "<double>", '"<string>"'
//
// This driver is a lightweight stand-alone implementation — it does NOT
// require the Caramel ORM; it uses the DriverInterface contract and an
// injectable query callback so callers can wire up the real DB.

#include "../feature.hpp"

#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace caramel::pennant::drivers {

// ---------------------------------------------------------------------------
// Row type returned/accepted by the query callbacks
// ---------------------------------------------------------------------------
struct FeatureRow {
    std::string name;
    std::string scope_type;
    std::string scope_id;
    std::string value;   // serialised FeatureValue (see serialize/deserialize)
};

// ---------------------------------------------------------------------------
// Serialization helpers — convert FeatureValue ↔ stored string
// ---------------------------------------------------------------------------
inline std::string serialize_value(const FeatureValue& v) {
    if (std::holds_alternative<std::monostate>(v)) return "null";
    if (auto* b = std::get_if<bool>(&v))           return *b ? "true" : "false";
    if (auto* i = std::get_if<int>(&v))            return std::to_string(*i);
    if (auto* d = std::get_if<double>(&v))         return std::to_string(*d);
    if (auto* s = std::get_if<std::string>(&v))    return "\"" + *s + "\"";
    return "null";
}

inline FeatureValue deserialize_value(const std::string& raw) {
    if (raw == "null")  return std::monostate{};
    if (raw == "true")  return true;
    if (raw == "false") return false;
    if (!raw.empty() && raw.front() == '"' && raw.back() == '"')
        return raw.substr(1, raw.size() - 2);
    // Try int then double
    try {
        std::size_t pos = 0;
        int i = std::stoi(raw, &pos);
        if (pos == raw.size()) return i;
    } catch (...) {}
    try {
        std::size_t pos = 0;
        double d = std::stod(raw, &pos);
        if (pos == raw.size()) return d;
    } catch (...) {}
    return std::monostate{};
}

// ---------------------------------------------------------------------------
// DatabaseDriver
//
// Callers supply three callbacks at construction time (dependency injection):
//   find_fn   — look up a single row by (name, scope_type, scope_id)
//   upsert_fn — insert or update a row
//   delete_fn — remove rows matching a predicate
//   flush_fn  — remove ALL feature rows
//
// In a real app these would be thin wrappers around the Caramel QueryBuilder.
// ---------------------------------------------------------------------------
using FindFn   = std::function<std::optional<FeatureRow>(
                    const std::string& name, const std::string& scope_type, const std::string& scope_id)>;
using UpsertFn = std::function<void(const FeatureRow&)>;
using DeleteFn = std::function<void(const std::string& name, const std::string& scope_type, const std::string& scope_id)>;
using PurgeFn  = std::function<void(const std::string& name)>;
using FlushFn  = std::function<void()>;

class DatabaseDriver : public DriverInterface {
public:
    DatabaseDriver(FindFn find, UpsertFn upsert, DeleteFn del, PurgeFn purge, FlushFn flush_fn)
        : find_(std::move(find))
        , upsert_(std::move(upsert))
        , delete_(std::move(del))
        , purge_(std::move(purge))
        , flush_fn_(std::move(flush_fn))
    {}

    std::optional<FeatureValue> get(
        const std::string& feature, const FeatureScope& scope) override
    {
        auto row = find_(feature, scope.type, scope.id);
        if (row) return deserialize_value(row->value);

        // Fall back to "everyone" scope
        if (scope.type != "everyone") {
            auto gscope = FeatureScope::everyone();
            auto grow = find_(feature, gscope.type, gscope.id);
            if (grow) return deserialize_value(grow->value);
        }
        return std::nullopt;
    }

    void set(
        const std::string& feature, const FeatureScope& scope,
        const FeatureValue& value) override
    {
        upsert_({feature, scope.type, scope.id, serialize_value(value)});
    }

    void remove(
        const std::string& feature, const FeatureScope& scope) override
    {
        delete_(feature, scope.type, scope.id);
    }

    void purge(const std::string& feature) override {
        purge_(feature);
    }

    void flush() override {
        flush_fn_();
    }

private:
    FindFn   find_;
    UpsertFn upsert_;
    DeleteFn delete_;
    PurgeFn  purge_;
    FlushFn  flush_fn_;
};

} // namespace caramel::pennant::drivers
