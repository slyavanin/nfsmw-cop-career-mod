#pragma once
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Vehicle/VehicleInstance.h>

namespace cpa::nfs
{
// Display name through the mod's language tables, which include its own text overrides.
const char* GetVehicleDisplayName(const CVehicle& vehicle);
} // namespace cpa::nfs
