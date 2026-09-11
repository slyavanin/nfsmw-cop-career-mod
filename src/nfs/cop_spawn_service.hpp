#pragma once

#include "core/vector3.hpp"

namespace cpa::nfs
{
// Native service adapter. The caller chooses the vehicle, transform and role.
class CopSpawnService final
{
public:
    static bool Enqueue(
        const Vector3& position,
        const Vector3& heading,
        const char* vehicleName,
        bool inPursuit,
        bool roadblock
    );
};
} // namespace cpa::nfs
