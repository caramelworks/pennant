#pragma once
// caramel/pennant/drivers/array.hpp — In-memory feature flag driver
//
// Stores all feature values in a std::map keyed by "feature|scope_key".
// Ideal for testing and for apps that define features statically.
// Not persisted across requests.

#include "../feature.hpp"

#include <map>
#include <optional>
#include <string>

namespace caramel::pennant::drivers {

class ArrayDriver : public DriverInterface {
public:
    std::optional<FeatureValue> get(
        const std::string& feature, const FeatureScope& scope) override
    {
        auto key = make_key(feature, scope);
        auto it = store_.find(key);
        if (it != store_.end()) return it->second;

        // Also check "everyone" scope as a fallback
        if (scope.type != "everyone") {
            auto gkey = make_key(feature, FeatureScope::everyone());
            auto git = store_.find(gkey);
            if (git != store_.end()) return git->second;
        }
        return std::nullopt;
    }

    void set(
        const std::string& feature, const FeatureScope& scope,
        const FeatureValue& value) override
    {
        store_[make_key(feature, scope)] = value;
    }

    void remove(
        const std::string& feature, const FeatureScope& scope) override
    {
        store_.erase(make_key(feature, scope));
    }

    void purge(const std::string& feature) override {
        for (auto it = store_.begin(); it != store_.end(); ) {
            if (it->first.starts_with(feature + "|"))
                it = store_.erase(it);
            else
                ++it;
        }
    }

    void flush() override {
        store_.clear();
    }

    // Inspect raw storage (testing aid)
    const std::map<std::string, FeatureValue>& raw() const { return store_; }
    std::size_t size() const { return store_.size(); }

private:
    std::map<std::string, FeatureValue> store_;

    static std::string make_key(const std::string& feature, const FeatureScope& scope) {
        return feature + "|" + scope.key();
    }
};

} // namespace caramel::pennant::drivers
