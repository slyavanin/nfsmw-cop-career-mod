#pragma once

#include <cstddef>
#include <type_traits>

namespace NFSMWSDK
{
// Value representation of MW05::UMath::Vector3. No native ownership or calls.
struct Vector3
{
    float x;
    float y;
    float z;
};

constexpr float CalculateDistanceSquared(const Vector3& a, const Vector3& b)
{
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    const float dz = a.z - b.z;
    return dx * dx + dy * dy + dz * dz;
}

static_assert(std::is_standard_layout_v<Vector3>);
static_assert(sizeof(Vector3) == 12);
static_assert(alignof(Vector3) == alignof(float));
static_assert(offsetof(Vector3, x) == 0);
static_assert(offsetof(Vector3, y) == 4);
static_assert(offsetof(Vector3, z) == 8);
} // namespace NFSMWSDK
