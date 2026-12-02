# Caramel Pennant

C++ port of Laravel Pennant — feature flags.

## Components
1. **feature_manager** — Define, resolve, check features
2. **drivers** — Array driver, database driver
3. **scoping** — Per-user/team feature resolution
4. **middleware** — EnsureFeaturesAreActive
5. **config** — Default driver, feature definitions
6. **tests** — Unit tests

## File Structure
```
include/caramel/pennant/
  pennant.hpp
  feature.hpp
  drivers/array.hpp
  drivers/database.hpp
  middleware.hpp
  service_provider.hpp

tests/pennant.cpp → pennant_unit
```
