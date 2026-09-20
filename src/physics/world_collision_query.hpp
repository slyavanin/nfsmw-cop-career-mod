#pragma once
#include "core/vector3.hpp"
#include <cstdint>
namespace cpa::nfs
{
// Native query contains exclusion mask and flags. Hit layout stays opaque.
// Borrowed instances are only valid for the current synchronous call.
class WorldCollisionQueryView final
{
public:
    explicit WorldCollisionQueryView(
    void* query) :
        m_query(query)
    {
    }
    std::uint32_t GetExclusionMask() const;
    void SetExclusionMask(std::uint32_t mask) const;
    int Execute(void* segment, void* result, int flags) const;
    static bool IsSupported();
    // Owns scratch storage for one call. Coordinates are physics-space, Y up.
    // -1 indicates invalid input or unsupported native code, 0 no collision.
    static int Trace(const Vector3& from, const Vector3& to, std::uint32_t exclusions, std::uint32_t flags, int mode);

private:
    void* m_query;
};
} // namespace cpa::nfs
