#pragma once
namespace cpa::nfs
{
// Borrowed native interpolators/map. Entry points are validated by the menu
// installer; these views must not outlive the current screen callback.
class MapInterpolatorView final
{
public:
    explicit MapInterpolatorView(
    void* object) :
        m_object(object)
    {
    }
    void SetDestination(const float (&position)[2]) const;
    void SnapToDestination() const;

private:
    void* m_object;
};
class FrontendMapView final
{
public:
    explicit FrontendMapView(
    void* object) :
        m_object(object)
    {
    }
    bool IsValid() const;
    void Setup(void* resource) const;
    MapInterpolatorView GetZoom() const;
    MapInterpolatorView GetPosition() const;
    void Update() const;

private:
    void* m_object;
};
} // namespace cpa::nfs
