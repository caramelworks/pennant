#pragma once
// caramel/pennant/service_provider.hpp — PennantServiceProvider
//
// Auto-registered by `caramel install pennant`.
// Binds PennantConfig and FeatureManager into the application container.

#include "config.hpp"
#include "pennant.hpp"

#include <caramel/service_provider.hpp>
#include <caramel/container.hpp>

#include <memory>
#include <string>
#include <vector>

namespace caramel::pennant {

class PennantServiceProvider : public caramel::ServiceProvider {
public:
    void register_services(caramel::Container& container) override {
        // Bind the default config.
        container.singleton<PennantConfig>([](caramel::Container&) {
            return std::make_shared<PennantConfig>(default_config());
        });

        // Bind the FeatureManager singleton (uses array driver by default).
        container.singleton<FeatureManager>([](caramel::Container&) {
            return std::make_shared<FeatureManager>();
        });
    }

    void boot(caramel::Application& /*app*/) override {
        // In a full integration: load feature definitions from config,
        // register "feature" middleware alias, wire up DB driver if configured.
    }

    bool is_deferred() const override { return true; }

    std::vector<std::string> provides() const override {
        return {"caramel.pennant.config", "caramel.pennant.manager"};
    }
};

} // namespace caramel::pennant
