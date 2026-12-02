#pragma once
// caramel/pennant/pennant.hpp — FeatureManager and Feature facade
//
// FeatureManager: stateful object; holds feature definitions and a driver.
// Feature:        static facade backed by a process-global FeatureManager.
//
// Typical usage:
//
//   // Define at startup:
//   Feature::define("new-dashboard", [](const FeatureScope& scope) -> FeatureValue {
//       return scope.id == "42";   // only active for user 42
//   });
//
//   // Check anywhere:
//   if (Feature::active("new-dashboard", FeatureScope{"user", user_id})) { ... }
//
//   // Explicit activate/deactivate (overrides resolver):
//   Feature::activate("dark-mode", FeatureScope{"user", "7"});
//   Feature::deactivate("dark-mode", FeatureScope{"user", "7"});
//
//   // Global activation:
//   Feature::activate_for_everyone("maintenance-mode");

#include "feature.hpp"
#include "drivers/array.hpp"

#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace caramel::pennant {

// ---------------------------------------------------------------------------
// FeatureManager
// ---------------------------------------------------------------------------
class FeatureManager {
public:
    // Construct with an explicit driver (defaults to ArrayDriver).
    explicit FeatureManager(std::shared_ptr<DriverInterface> driver = nullptr)
        : driver_(driver ? std::move(driver)
                         : std::make_shared<drivers::ArrayDriver>())
    {}

    // -----------------------------------------------------------------------
    // Registration
    // -----------------------------------------------------------------------

    // Define a feature with a resolver callback.
    void define(std::string name, FeatureResolver resolver) {
        std::lock_guard lock(mu_);
        definitions_[name] = std::move(resolver);
    }

    // Define a feature with a constant value.
    void define(std::string name, FeatureValue constant) {
        define(std::move(name), [constant](const FeatureScope&) {
            return constant;
        });
    }

    // -----------------------------------------------------------------------
    // Querying
    // -----------------------------------------------------------------------

    // Check if feature is active for the given scope.
    bool active(const std::string& feature, const FeatureScope& scope) {
        return feature_is_active(value(feature, scope));
    }

    // Get the full value of a feature for the given scope.
    FeatureValue value(const std::string& feature, const FeatureScope& scope) {
        // 1. Check driver storage first (explicitly set values win).
        auto stored = driver_->get(feature, scope);
        if (stored.has_value()) return *stored;

        // 2. Run the resolver if defined.
        {
            std::lock_guard lock(mu_);
            auto it = definitions_.find(feature);
            if (it != definitions_.end()) {
                FeatureValue resolved = it->second(scope);
                // Cache the resolved value in the driver.
                driver_->set(feature, scope, resolved);
                return resolved;
            }
        }

        // 3. Unknown feature → inactive (false).
        return false;
    }

    // Check all listed features — returns true only if ALL are active.
    bool all_active(const std::vector<std::string>& features, const FeatureScope& scope) {
        for (const auto& f : features) {
            if (!active(f, scope)) return false;
        }
        return true;
    }

    // Check any listed feature — returns true if at least one is active.
    bool any_active(const std::vector<std::string>& features, const FeatureScope& scope) {
        for (const auto& f : features) {
            if (active(f, scope)) return true;
        }
        return false;
    }

    // -----------------------------------------------------------------------
    // Activation / Deactivation
    // -----------------------------------------------------------------------

    void activate(const std::string& feature, const FeatureScope& scope) {
        driver_->set(feature, scope, true);
    }

    void deactivate(const std::string& feature, const FeatureScope& scope) {
        driver_->set(feature, scope, false);
    }

    void activate_for_everyone(const std::string& feature) {
        driver_->set(feature, FeatureScope::everyone(), true);
    }

    void deactivate_for_everyone(const std::string& feature) {
        driver_->set(feature, FeatureScope::everyone(), false);
    }

    // Set an arbitrary value (rich feature flag).
    void set_value(const std::string& feature, const FeatureScope& scope,
                   const FeatureValue& val) {
        driver_->set(feature, scope, val);
    }

    // -----------------------------------------------------------------------
    // Maintenance
    // -----------------------------------------------------------------------

    // Forget the stored value for a scope (re-resolves on next access).
    void forget(const std::string& feature, const FeatureScope& scope) {
        driver_->remove(feature, scope);
    }

    // Purge all stored values for a feature.
    void purge(const std::string& feature) {
        driver_->purge(feature);
    }

    // Flush all stored values.
    void flush() {
        driver_->flush();
    }

    // -----------------------------------------------------------------------
    // Driver access
    // -----------------------------------------------------------------------
    DriverInterface& driver() { return *driver_; }
    void set_driver(std::shared_ptr<DriverInterface> d) { driver_ = std::move(d); }

private:
    std::shared_ptr<DriverInterface>              driver_;
    std::unordered_map<std::string, FeatureResolver> definitions_;
    std::mutex                                    mu_;
};

// ---------------------------------------------------------------------------
// Feature — static facade over a process-global FeatureManager
// ---------------------------------------------------------------------------
class Feature {
public:
    // -----------------------------------------------------------------------
    // Global instance management
    // -----------------------------------------------------------------------
    static FeatureManager& manager() {
        static FeatureManager instance;
        return instance;
    }

    // Replace the global manager (useful for testing).
    static void set_manager(std::shared_ptr<FeatureManager> mgr) {
        manager_ptr() = std::move(mgr);
        // Redirect manager() calls to the custom instance? No — provide
        // a separate accessor to keep the common path simple.
    }

    // Reset to a fresh manager (testing).
    static void reset() {
        manager_ptr().reset();
    }

    // -----------------------------------------------------------------------
    // Registration
    // -----------------------------------------------------------------------
    static void define(std::string name, FeatureResolver resolver) {
        get().define(std::move(name), std::move(resolver));
    }

    static void define(std::string name, FeatureValue constant) {
        get().define(std::move(name), std::move(constant));
    }

    // -----------------------------------------------------------------------
    // Querying
    // -----------------------------------------------------------------------
    static bool active(const std::string& feature, const FeatureScope& scope) {
        return get().active(feature, scope);
    }

    static FeatureValue value(const std::string& feature, const FeatureScope& scope) {
        return get().value(feature, scope);
    }

    static bool all_active(const std::vector<std::string>& features, const FeatureScope& scope) {
        return get().all_active(features, scope);
    }

    static bool any_active(const std::vector<std::string>& features, const FeatureScope& scope) {
        return get().any_active(features, scope);
    }

    // -----------------------------------------------------------------------
    // Activation / Deactivation
    // -----------------------------------------------------------------------
    static void activate(const std::string& feature, const FeatureScope& scope) {
        get().activate(feature, scope);
    }

    static void deactivate(const std::string& feature, const FeatureScope& scope) {
        get().deactivate(feature, scope);
    }

    static void activate_for_everyone(const std::string& feature) {
        get().activate_for_everyone(feature);
    }

    static void deactivate_for_everyone(const std::string& feature) {
        get().deactivate_for_everyone(feature);
    }

    static void set_value(const std::string& feature, const FeatureScope& scope,
                          const FeatureValue& val) {
        get().set_value(feature, scope, val);
    }

    // -----------------------------------------------------------------------
    // Maintenance
    // -----------------------------------------------------------------------
    static void forget(const std::string& feature, const FeatureScope& scope) {
        get().forget(feature, scope);
    }

    static void purge(const std::string& feature) {
        get().purge(feature);
    }

    static void flush() {
        get().flush();
    }

private:
    // Returns the active manager (custom or the static default).
    static FeatureManager& get() {
        if (auto& p = manager_ptr()) return *p;
        return manager();
    }

    static std::shared_ptr<FeatureManager>& manager_ptr() {
        static std::shared_ptr<FeatureManager> ptr;
        return ptr;
    }
};

} // namespace caramel::pennant
