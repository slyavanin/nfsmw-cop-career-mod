#pragma once

#include "core/vector3.hpp"

namespace cpa::nfs
{
// Native service adapter. The caller chooses the vehicle, transform and role.
class CopSpawnService final
{
public:
    bool Enqueue(
        const Vector3& position,
        const Vector3& heading,
        const char* vehicleName,
        bool inPursuit,
        bool roadblock
    ) const;
};
} // namespace cpa::nfs
