#pragma once
#include "platform/mw05/types.hpp"
namespace cpa::nfs
{
// Borrowed native interpolators/map. Entry points are validated by the menu
// installer; these views must not outlive the current screen callback.
class MapInterpolatorView final
{
public:
    explicit MapInterpolatorView(
    native::MapInterpolator* object) :
        m_object(object)
    {
    }
    void SetDestination(const float (&position)[2]) const;
    void SnapToDestination() const;

private:
    native::MapInterpolator* m_object;
};
class FrontendMapView final
{
public:
    explicit FrontendMapView(
    native::FrontendMap* object) :
        m_object(object)
    {
    }
    bool IsValid() const;
    void Setup(native::FrontendMapResource* resource) const;
    MapInterpolatorView GetZoom() const;
    MapInterpolatorView GetPosition() const;
    void Update() const;

private:
    native::FrontendMap* m_object;
};
} // namespace cpa::nfs
