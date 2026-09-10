#pragma once

#include <cstddef>
#include <type_traits>

namespace cpa {

// Value representation of MW05::UMath::Vector3. No native ownership or calls.
struct Vector3 {
    float x;
    float y;
    float z;
};

static_assert(std::is_standard_layout_v<Vector3>);
static_assert(sizeof(Vector3) == 12);
static_assert(alignof(Vector3) == alignof(float));
static_assert(offsetof(Vector3, x) == 0);
static_assert(offsetof(Vector3, y) == 4);
static_assert(offsetof(Vector3, z) == 8);

}  // namespace cpa
