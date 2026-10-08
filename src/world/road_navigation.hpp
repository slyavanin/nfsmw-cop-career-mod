#pragma once
#include "core/vector3.hpp"
#include "platform/mw05/layouts.hpp"
#include "platform/mw05/road_navigation.hpp"
#include <cstdint>

namespace cpa::nfs
{
// Owns one native navigation cursor. Its internal links cannot be copied.
class RoadNavigation final
{
public:
    static bool IsAvailable();
    // Requires IsAvailable(); construct and destroy within one world callback.
    RoadNavigation();
    ~RoadNavigation();
    RoadNavigation(const RoadNavigation&) = delete;
    RoadNavigation& operator=(const RoadNavigation&) = delete;
    bool Initialize(const Vector3& position, const Vector3& heading);
    void Advance(float distance, const Vector3& heading);
    bool IsValid() const;
    Vector3 GetPosition() const;
    Vector3 GetHeading() const;

private:
    alignas(game::layout::NativeVectorAlignment) std::uint8_t m_storage[game::mw05::RoadNavigation::Size]{};
};
} // namespace cpa::nfs
