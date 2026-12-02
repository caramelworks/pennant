// stubs/create_features_table.cpp
// Published to database/migrations/ by `caramel install pennant`.
//
// Creates the `features` table used by the DatabaseDriver.

#include <caramel/database/schema.hpp>

struct CreateFeaturesTable {
    void up(caramel::Schema& schema) {
        schema.create("features", [](auto& table) {
            table.id();
            table.string("name");
            table.string("scope_type").default_value("user");
            table.string("scope_id");
            table.text("value").nullable();
            table.timestamps();

            table.unique({"name", "scope_type", "scope_id"});
        });
    }

    void down(caramel::Schema& schema) {
        schema.drop("features");
    }
};
