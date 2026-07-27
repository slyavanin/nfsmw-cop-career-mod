#pragma once

#include <cstdint>

#include "pursuit/player_pursuit_ai.hpp"

namespace cpa::nfs {

void* FindIVehicle(void* simable);
void* FindVehicleInterface(
    void* vehicle, std::uintptr_t handleFunction);
const Vector3* VehiclePosition(void* vehicle);
float VehicleAbsoluteSpeed(void* vehicle);
bool VehicleHeading(void* vehicle, Vector3* heading);
bool SetVehicleGlare(void* vehicle, std::uint32_t light, bool enabled);
void SetVehiclePoliceLights(void* vehicle, bool enabled);
const char* VehicleName(void* vehicle);
bool VehicleDestroyed(void* vehicle);
bool VehicleActive(void* vehicle);
void* VehicleAI(void* vehicle);
void* VehiclePursuit(void* ai);
void* AiPersonalTarget(void* ai);
void* AiVehicleObject(void* ai);
bool IsPoliceAi(void* ai);
bool SetAiRacerBustedGoal(void* simable, void* pursuitAi);
bool CommitAiRacerBust(void* vehicle);

}  // namespace cpa::nfs
