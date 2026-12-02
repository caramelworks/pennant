# Caramel Pennant

Feature flags for the Caramel C++ framework — a port of [Laravel Pennant](https://laravel.com/docs/pennant).

## Installation

```bash
caramel install pennant
```

This publishes `config/pennant.hpp` and a `create_features_table` migration (for the database driver).

## Quick Start

```cpp
#include <caramel/pennant.hpp>
using namespace caramel::pennant;

// ── 1. Define features at startup ──────────────────────────────────────────

Feature::define("new-dashboard", [](const FeatureScope& scope) -> FeatureValue {
    // Active for beta users (IDs 1–100)
    int uid = std::stoi(scope.id);
    return uid <= 100;
});

Feature::define("plan", [](const FeatureScope& scope) -> FeatureValue {
    // Rich value — returns the user's plan tier
    if (scope.id == "42") return std::string("enterprise");
    return std::string("free");
});

// ── 2. Check features ──────────────────────────────────────────────────────

FeatureScope user{"user", std::to_string(user.id)};

if (Feature::active("new-dashboard", user)) {
    // show the new dashboard
}

auto plan = Feature::value("plan", user);
// std::get<std::string>(plan) == "enterprise"

// ── 3. Explicit activation / deactivation ──────────────────────────────────

Feature::activate("dark-mode", user);          // force on for one user
Feature::deactivate("dark-mode", user);        // force off
Feature::activate_for_everyone("maintenance"); // global kill-switch

// ── 4. Bulk checks ─────────────────────────────────────────────────────────

if (Feature::all_active({"new-dashboard", "dark-mode"}, user)) { ... }
if (Feature::any_active({"beta-search", "ai-search"}, user))   { ... }

// ── 5. Middleware ───────────────────────────────────────────────────────────

// In route definition — gate a route behind one or more feature flags:
EnsureFeaturesAreActive mw(
    {"new-dashboard"},
    [&req]{ return FeatureScope{"user", req.user_id()}; }
);
// Returns HTTP 400 if the feature is inactive for the resolved scope.
```

## Configuration

```cpp
// config/pennant.hpp (published by `caramel install pennant`)
inline void configure_pennant(caramel::pennant::PennantConfig& cfg) {
    cfg.default_driver = "database"; // "array" (default) or "database"
    cfg.table          = "features";
    cfg.cache_resolved = true;
}
```

## Drivers

| Driver   | Description                                |
|----------|--------------------------------------------|
| `array`  | In-memory, per-process. Default.           |
| `database` | Persistent via the `features` table.    |

The **array** driver is ideal for tests and statically-defined flags.
The **database** driver persists flags across requests and processes.

## Namespace

```
caramel::pennant
```

Headers: `include/caramel/pennant/`
