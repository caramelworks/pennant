// tests/pennant.cpp — Pennant unit tests (~60 assertions)
#include <caramel/pennant.hpp>

#include <cassert>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

using namespace caramel::pennant;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
static int g_pass = 0;
static int g_fail = 0;

#define CHECK(expr)                                                      \
    do {                                                                 \
        if (!(expr)) {                                                   \
            std::cerr << "FAIL [" << __LINE__ << "]: " #expr "\n";      \
            ++g_fail;                                                    \
        } else {                                                         \
            ++g_pass;                                                    \
        }                                                                \
    } while (false)

// ---------------------------------------------------------------------------
// 1. FeatureValue helpers
// ---------------------------------------------------------------------------
void test_feature_value() {
    std::cout << "--- feature value helpers\n";

    CHECK(feature_is_active(true));
    CHECK(!feature_is_active(false));
    CHECK(!feature_is_active(std::monostate{}));
    CHECK(feature_is_active(std::string("premium")));
    CHECK(!feature_is_active(std::string("")));
    CHECK(feature_is_active(42));
    CHECK(!feature_is_active(0));
    CHECK(feature_is_active(1.5));
    CHECK(!feature_is_active(0.0));

    CHECK(feature_value_to_string(true)              == "true");
    CHECK(feature_value_to_string(false)             == "false");
    CHECK(feature_value_to_string(std::monostate{})  == "null");
    CHECK(feature_value_to_string(std::string("hi")) == "hi");
}

// ---------------------------------------------------------------------------
// 2. FeatureScope
// ---------------------------------------------------------------------------
void test_scope() {
    std::cout << "--- feature scope\n";

    FeatureScope u1{"user", "1"};
    FeatureScope u2{"user", "2"};
    FeatureScope ev = FeatureScope::everyone();
    FeatureScope no = FeatureScope::none();

    CHECK((u1 == FeatureScope{"user", "1"}));
    CHECK(!(u1 == u2));
    CHECK(ev.type == "everyone");
    CHECK(ev.id   == "*");
    CHECK(no.type == "none");
    CHECK(u1.key() == "user:1");
    CHECK(ev.key() == "everyone:*");
}

// ---------------------------------------------------------------------------
// 3. ArrayDriver
// ---------------------------------------------------------------------------
void test_array_driver() {
    std::cout << "--- array driver\n";

    drivers::ArrayDriver d;
    FeatureScope u1{"user", "1"};
    FeatureScope u2{"user", "2"};

    // Not set → nullopt
    CHECK(!d.get("feat", u1).has_value());

    // Set + get
    d.set("feat", u1, true);
    auto v = d.get("feat", u1);
    CHECK(v.has_value());
    CHECK(std::get<bool>(*v) == true);

    // Different scope → still nullopt
    CHECK(!d.get("feat", u2).has_value());

    // Everyone fallback
    d.set("feat", FeatureScope::everyone(), false);
    auto v2 = d.get("feat", u2);
    CHECK(v2.has_value());
    CHECK(std::get<bool>(*v2) == false);

    // Remove u1's specific value — falls back to "everyone" scope (false)
    d.remove("feat", u1);
    auto v_after_remove = d.get("feat", u1);
    CHECK(v_after_remove.has_value());                     // everyone fallback active
    CHECK(std::get<bool>(*v_after_remove) == false);

    // Purge — wipes all scopes for "feat"
    d.set("feat", u1, true);
    d.set("feat", u2, true);
    d.purge("feat");
    CHECK(!d.get("feat", u1).has_value());
    CHECK(!d.get("feat", u2).has_value());

    // Flush
    d.set("featA", u1, true);
    d.set("featB", u1, false);
    CHECK(d.size() == 2);
    d.flush();
    CHECK(d.size() == 0);
}

// ---------------------------------------------------------------------------
// 4. DatabaseDriver serialisation
// ---------------------------------------------------------------------------
void test_database_driver_serialization() {
    std::cout << "--- database driver serialization\n";

    using namespace caramel::pennant::drivers;

    CHECK(serialize_value(std::monostate{})       == "null");
    CHECK(serialize_value(true)                    == "true");
    CHECK(serialize_value(false)                   == "false");
    CHECK(serialize_value(42)                      == "42");
    CHECK(serialize_value(std::string("premium"))  == "\"premium\"");

    CHECK(std::holds_alternative<std::monostate>(deserialize_value("null")));
    CHECK(std::get<bool>(deserialize_value("true"))  == true);
    CHECK(std::get<bool>(deserialize_value("false")) == false);
    CHECK(std::get<int>(deserialize_value("42"))     == 42);
    CHECK(std::get<std::string>(deserialize_value("\"premium\"")) == "premium");
}

// ---------------------------------------------------------------------------
// 5. DatabaseDriver storage via callbacks
// ---------------------------------------------------------------------------
void test_database_driver_storage() {
    std::cout << "--- database driver storage\n";

    using namespace caramel::pennant::drivers;

    // Simple in-process store to back the callbacks
    std::map<std::string, FeatureRow> store;

    auto make_key = [](const std::string& name, const std::string& st, const std::string& sid) {
        return name + "|" + st + "|" + sid;
    };

    FindFn find = [&](const std::string& n, const std::string& st, const std::string& sid)
        -> std::optional<FeatureRow>
    {
        auto it = store.find(make_key(n, st, sid));
        if (it != store.end()) return it->second;
        return std::nullopt;
    };
    UpsertFn upsert = [&](const FeatureRow& r) {
        store[make_key(r.name, r.scope_type, r.scope_id)] = r;
    };
    DeleteFn del = [&](const std::string& n, const std::string& st, const std::string& sid) {
        store.erase(make_key(n, st, sid));
    };
    PurgeFn purge = [&](const std::string& name) {
        for (auto it = store.begin(); it != store.end(); ) {
            if (it->second.name == name) it = store.erase(it);
            else ++it;
        }
    };
    FlushFn flush = [&]() { store.clear(); };

    DatabaseDriver d(find, upsert, del, purge, flush);

    FeatureScope u1{"user", "1"};
    CHECK(!d.get("flag", u1).has_value());

    d.set("flag", u1, true);
    auto v = d.get("flag", u1);
    CHECK(v.has_value());
    CHECK(feature_is_active(*v));

    d.set("flag", u1, false);
    auto v2 = d.get("flag", u1);
    CHECK(v2.has_value());
    CHECK(!feature_is_active(*v2));

    // everyone fallback
    FeatureScope u2{"user", "2"};
    d.set("flag", FeatureScope::everyone(), true);
    auto v3 = d.get("flag", u2);
    CHECK(v3.has_value());
    CHECK(feature_is_active(*v3));
}

// ---------------------------------------------------------------------------
// 6. FeatureManager — basic define + active
// ---------------------------------------------------------------------------
void test_manager_basic() {
    std::cout << "--- feature manager basic\n";

    FeatureManager mgr;

    // Define with bool constant
    mgr.define("dark-mode", true);
    CHECK(mgr.active("dark-mode", FeatureScope{"user", "1"}));
    CHECK(mgr.active("dark-mode", FeatureScope{"user", "2"}));

    // Define with false constant
    mgr.define("beta", false);
    CHECK(!mgr.active("beta", FeatureScope{"user", "1"}));

    // Unknown feature defaults to false
    CHECK(!mgr.active("unknown-feature", FeatureScope{"user", "1"}));
}

// ---------------------------------------------------------------------------
// 7. FeatureManager — resolver callback
// ---------------------------------------------------------------------------
void test_manager_resolver() {
    std::cout << "--- feature manager resolver\n";

    FeatureManager mgr;

    // Beta only for user IDs 1 and 2
    mgr.define("beta", [](const FeatureScope& scope) -> FeatureValue {
        return scope.id == "1" || scope.id == "2";
    });

    CHECK(mgr.active("beta", FeatureScope{"user", "1"}));
    CHECK(mgr.active("beta", FeatureScope{"user", "2"}));
    CHECK(!mgr.active("beta", FeatureScope{"user", "3"}));

    // Rich value — returns the user's tier
    mgr.define("plan", [](const FeatureScope& scope) -> FeatureValue {
        if (scope.id == "1") return std::string("pro");
        if (scope.id == "2") return std::string("free");
        return std::monostate{};
    });

    auto v1 = mgr.value("plan", FeatureScope{"user", "1"});
    auto v2 = mgr.value("plan", FeatureScope{"user", "2"});
    auto v3 = mgr.value("plan", FeatureScope{"user", "3"});
    CHECK(std::get<std::string>(v1) == "pro");
    CHECK(std::get<std::string>(v2) == "free");
    CHECK(std::holds_alternative<std::monostate>(v3));
}

// ---------------------------------------------------------------------------
// 8. FeatureManager — activate / deactivate
// ---------------------------------------------------------------------------
void test_manager_activation() {
    std::cout << "--- feature manager activation\n";

    FeatureManager mgr;
    FeatureScope u1{"user", "1"};
    FeatureScope u2{"user", "2"};

    // Activate explicitly
    mgr.activate("dark-mode", u1);
    CHECK(mgr.active("dark-mode", u1));
    CHECK(!mgr.active("dark-mode", u2));

    // Deactivate
    mgr.deactivate("dark-mode", u1);
    CHECK(!mgr.active("dark-mode", u1));

    // For everyone
    mgr.activate_for_everyone("maintenance");
    CHECK(mgr.active("maintenance", u1));
    CHECK(mgr.active("maintenance", u2));

    mgr.deactivate_for_everyone("maintenance");
    CHECK(!mgr.active("maintenance", u1));
    CHECK(!mgr.active("maintenance", u2));
}

// ---------------------------------------------------------------------------
// 9. FeatureManager — set_value (rich flags)
// ---------------------------------------------------------------------------
void test_manager_rich_values() {
    std::cout << "--- feature manager rich values\n";

    FeatureManager mgr;
    FeatureScope u{"user", "7"};

    mgr.set_value("plan", u, std::string("enterprise"));
    auto v = mgr.value("plan", u);
    CHECK(std::get<std::string>(v) == "enterprise");
    CHECK(feature_is_active(v));  // non-empty string = active

    mgr.set_value("score", u, 95);
    auto sv = mgr.value("score", u);
    CHECK(std::get<int>(sv) == 95);
}

// ---------------------------------------------------------------------------
// 10. FeatureManager — all_active / any_active
// ---------------------------------------------------------------------------
void test_manager_bulk_checks() {
    std::cout << "--- feature manager bulk checks\n";

    FeatureManager mgr;
    FeatureScope u{"user", "1"};

    mgr.define("a", true);
    mgr.define("b", true);
    mgr.define("c", false);

    CHECK(mgr.all_active({"a", "b"}, u));
    CHECK(!mgr.all_active({"a", "b", "c"}, u));

    CHECK(mgr.any_active({"a", "c"}, u));
    CHECK(!mgr.any_active({"c"}, u));
}

// ---------------------------------------------------------------------------
// 11. FeatureManager — forget / purge / flush
// ---------------------------------------------------------------------------
void test_manager_maintenance() {
    std::cout << "--- feature manager maintenance\n";

    FeatureManager mgr;
    FeatureScope u1{"user", "1"};
    FeatureScope u2{"user", "2"};

    mgr.activate("flag", u1);
    mgr.activate("flag", u2);

    // forget only u1
    mgr.forget("flag", u1);
    // u1's value is gone from driver; re-resolution returns false (no def)
    CHECK(!mgr.active("flag", u1));
    // u2 still active
    CHECK(mgr.active("flag", u2));

    // purge wipes u2 too
    mgr.purge("flag");
    CHECK(!mgr.active("flag", u2));

    // flush
    mgr.activate("x", u1);
    mgr.activate("y", u1);
    mgr.flush();
    CHECK(!mgr.active("x", u1));
    CHECK(!mgr.active("y", u1));
}

// ---------------------------------------------------------------------------
// 12. EnsureFeaturesAreActive middleware
// ---------------------------------------------------------------------------
void test_middleware() {
    std::cout << "--- ensure features are active middleware\n";

    FeatureManager mgr;
    FeatureScope u{"user", "5"};

    mgr.define("new-ui", true);
    mgr.define("dark-mode", false);

    caramel::Request  req;
    std::function<caramel::Response(const caramel::Request&)> next =
        [](const caramel::Request&) {
            return caramel::Response::ok("ok");
        };

    // All features active → passes through
    EnsureFeaturesAreActive mw_ok({"new-ui"}, [&]{ return u; }, &mgr);
    bool threw = false;
    try {
        auto resp = mw_ok.handle(req, next);
        CHECK(resp.status == 200);
    } catch (...) { threw = true; }
    CHECK(!threw);

    // Inactive feature → throws FeatureInactiveException
    EnsureFeaturesAreActive mw_bad({"dark-mode"}, [&]{ return u; }, &mgr);
    bool caught = false;
    try {
        mw_bad.handle(req, next);
    } catch (const FeatureInactiveException& e) {
        caught = true;
        CHECK(e.status() == 400);
        CHECK(e.feature() == "dark-mode");
    } catch (...) {}
    CHECK(caught);

    // Multiple features — fails on first inactive
    EnsureFeaturesAreActive mw_multi({"new-ui", "dark-mode"}, [&]{ return u; }, &mgr);
    bool caught2 = false;
    try {
        mw_multi.handle(req, next);
    } catch (const FeatureInactiveException&) {
        caught2 = true;
    } catch (...) {}
    CHECK(caught2);
}

// ---------------------------------------------------------------------------
// 13. PennantConfig defaults
// ---------------------------------------------------------------------------
void test_config() {
    std::cout << "--- pennant config defaults\n";

    PennantConfig cfg = default_config();
    CHECK(cfg.default_driver == "array");
    CHECK(cfg.table          == "features");
    CHECK(cfg.cache_resolved == true);
}

// ---------------------------------------------------------------------------
// 14. Feature static facade
// ---------------------------------------------------------------------------
void test_static_facade() {
    std::cout << "--- feature static facade\n";

    // Use a fresh standalone manager to avoid cross-test pollution
    auto mgr = std::make_shared<FeatureManager>();
    FeatureScope u{"user", "99"};

    mgr->define("splash", [](const FeatureScope& s) -> FeatureValue {
        return s.id == "99";
    });

    CHECK(mgr->active("splash", u));
    CHECK(!mgr->active("splash", FeatureScope{"user", "1"}));

    mgr->activate("extra", u);
    CHECK(mgr->active("extra", u));
    mgr->deactivate("extra", u);
    CHECK(!mgr->active("extra", u));
}

// ---------------------------------------------------------------------------
// main
// ---------------------------------------------------------------------------
int main() {
    test_feature_value();
    test_scope();
    test_array_driver();
    test_database_driver_serialization();
    test_database_driver_storage();
    test_manager_basic();
    test_manager_resolver();
    test_manager_activation();
    test_manager_rich_values();
    test_manager_bulk_checks();
    test_manager_maintenance();
    test_middleware();
    test_config();
    test_static_facade();

    std::cout << "\n=== " << g_pass << " passed, " << g_fail << " failed ===\n";
    return g_fail == 0 ? 0 : 1;
}
