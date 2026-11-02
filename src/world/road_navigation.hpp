#pragma once
#include "platform/sdk.hpp"
#include "core/vector3.hpp"
#include <NFSMODSDK/Game.MW05/Layouts.h>
#include <NFSMODSDK/Game.MW05/Abi/RoadNavigation.h>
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
    alignas(mw05::layout::NativeVectorAlignment) std::uint8_t m_storage[mw05::abi::RoadNavigation::Size]{};
};
} // namespace cpa::nfs
