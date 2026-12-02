#pragma once
// caramel/pennant/middleware.hpp — EnsureFeaturesAreActive middleware
//
// Rejects requests (HTTP 400) when any of the listed feature flags are not
// active for the current scope.
//
// Usage in route definition:
//
//   FeatureScope scope{"user", "42"};
//   EnsureFeaturesAreActive mw({"new-dashboard", "dark-mode"},
//                              [&]{ return scope; });
//   auto response = mw.handle(request, next);

#include "pennant.hpp"

#include <caramel/http.hpp>

#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

namespace caramel::pennant {

// ---------------------------------------------------------------------------
// FeatureInactiveException — thrown when a required feature is not active
// ---------------------------------------------------------------------------
class FeatureInactiveException : public caramel::HttpException {
public:
    explicit FeatureInactiveException(const std::string& feature)
        : caramel::HttpException(400,
              "Feature [" + feature + "] is not active for this scope.")
        , feature_(feature)
    {}

    const std::string& feature() const { return feature_; }

private:
    std::string feature_;
};

// ---------------------------------------------------------------------------
// EnsureFeaturesAreActive
//
// Checks that all listed features are active for the resolved scope.
// If any feature is inactive, throws FeatureInactiveException (HTTP 400).
//
// scope_resolver — callable that returns the FeatureScope for the request.
//                  Defaults to everyone() if not provided.
// manager        — the FeatureManager to query (defaults to Feature::manager()).
// ---------------------------------------------------------------------------
class EnsureFeaturesAreActive {
public:
    using ScopeResolver = std::function<FeatureScope()>;

    explicit EnsureFeaturesAreActive(
        std::vector<std::string> features,
        ScopeResolver            scope_resolver = nullptr,
        FeatureManager*          mgr = nullptr)
        : features_(std::move(features))
        , scope_resolver_(std::move(scope_resolver))
        , mgr_(mgr)
    {}

    caramel::Response handle(
        const caramel::Request&                                              request,
        const std::function<caramel::Response(const caramel::Request&)>&    next)
    {
        (void)request; // scope comes from scope_resolver_, not the request object

        FeatureScope scope = scope_resolver_
                             ? scope_resolver_()
                             : FeatureScope::everyone();

        FeatureManager& manager = mgr_ ? *mgr_ : Feature::manager();

        for (const auto& feature : features_) {
            if (!manager.active(feature, scope))
                throw FeatureInactiveException(feature);
        }

        return next(request);
    }

private:
    std::vector<std::string> features_;
    ScopeResolver            scope_resolver_;
    FeatureManager*          mgr_;
};

} // namespace caramel::pennant
