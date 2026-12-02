#pragma once
// caramel/pennant/feature.hpp — Core types for feature flags
//
// FeatureValue  — the resolved value of a feature (bool, string, int, double, or null)
// FeatureScope  — identifies the scope for which a feature is resolved (user, team, etc.)
// DriverInterface — abstract driver for storing/retrieving feature state

#include <functional>
#include <optional>
#include <string>
#include <variant>

namespace caramel::pennant {

// ---------------------------------------------------------------------------
// FeatureValue — what a feature resolves to.
// bool is the common case; strings/ints enable "rich" feature values.
// std::monostate represents "null" (feature not defined / no value).
// ---------------------------------------------------------------------------
using FeatureValue = std::variant<std::monostate, bool, std::string, int, double>;

// Convenience helpers
inline bool feature_is_active(const FeatureValue& v) {
    if (auto* b = std::get_if<bool>(&v))        return *b;
    if (auto* s = std::get_if<std::string>(&v)) return !s->empty();
    if (auto* i = std::get_if<int>(&v))         return *i != 0;
    if (auto* d = std::get_if<double>(&v))      return *d != 0.0;
    return false; // monostate = inactive
}

inline std::string feature_value_to_string(const FeatureValue& v) {
    if (std::holds_alternative<std::monostate>(v)) return "null";
    if (auto* b = std::get_if<bool>(&v))           return *b ? "true" : "false";
    if (auto* s = std::get_if<std::string>(&v))    return *s;
    if (auto* i = std::get_if<int>(&v))            return std::to_string(*i);
    if (auto* d = std::get_if<double>(&v))         return std::to_string(*d);
    return "null";
}

// ---------------------------------------------------------------------------
// FeatureScope — the entity for which a feature is resolved.
// type: "user", "team", "everyone", etc.
// id:   "42", "team_7", or "*" for global scope.
// ---------------------------------------------------------------------------
struct FeatureScope {
    std::string type = "user";
    std::string id   = "*";

    bool operator==(const FeatureScope& o) const {
        return type == o.type && id == o.id;
    }

    bool operator<(const FeatureScope& o) const {
        if (type != o.type) return type < o.type;
        return id < o.id;
    }

    std::string key() const { return type + ":" + id; }

    // Global scope — feature active for all scopes
    static FeatureScope everyone() { return {"everyone", "*"}; }
    static FeatureScope none()     { return {"none",     "*"}; }
};

// ---------------------------------------------------------------------------
// DriverInterface — storage backend for feature state
// ---------------------------------------------------------------------------
class DriverInterface {
public:
    virtual ~DriverInterface() = default;

    // Retrieve the stored value for (feature, scope). nullopt = not stored yet.
    virtual std::optional<FeatureValue> get(
        const std::string& feature, const FeatureScope& scope) = 0;

    // Persist a value for (feature, scope).
    virtual void set(
        const std::string& feature, const FeatureScope& scope,
        const FeatureValue& value) = 0;

    // Remove a stored value for (feature, scope).
    virtual void remove(
        const std::string& feature, const FeatureScope& scope) = 0;

    // Remove all stored values for a feature.
    virtual void purge(const std::string& feature) = 0;

    // Remove every stored value (across all features).
    virtual void flush() = 0;
};

// ---------------------------------------------------------------------------
// FeatureResolver — callback that computes a feature's value for a scope.
// Return FeatureValue (bool, string, etc.).
// ---------------------------------------------------------------------------
using FeatureResolver = std::function<FeatureValue(const FeatureScope&)>;

} // namespace caramel::pennant
