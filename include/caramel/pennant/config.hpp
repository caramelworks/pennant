#pragma once
// caramel/pennant/config.hpp — Default Pennant configuration
//
// Published to config/pennant.hpp in the user's project by `caramel install pennant`.
// Users edit the published copy; this header provides the defaults used by
// PennantServiceProvider when no published config is loaded.

#include <string>

namespace caramel::pennant {

struct PennantConfig {
    // Default storage driver: "array" (in-memory) or "database".
    std::string default_driver = "array";

    // Table name for the database driver.
    std::string table = "features";

    // Whether to cache resolved feature values in the driver during
    // the current request (reduces repeated resolver calls).
    bool cache_resolved = true;
};

inline PennantConfig default_config() {
    return PennantConfig{};
}

} // namespace caramel::pennant
