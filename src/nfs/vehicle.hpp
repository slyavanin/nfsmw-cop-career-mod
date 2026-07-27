#pragma once

#include <cstdint>

#include "pursuit/player_pursuit_ai.hpp"

namespace cpa::nfs {

class VehicleFacade final {
public:
    static void* Find(void* simable);
    static void* FindInterface(
        void* vehicle, std::uintptr_t handleFunction);
    static const Vector3* Position(void* vehicle);
    static float AbsoluteSpeed(void* vehicle);
    static bool Heading(void* vehicle, Vector3* heading);
    static bool SetGlare(
        void* vehicle, std::uint32_t light, bool enabled);
    static void SetPoliceLights(void* vehicle, bool enabled);
    static const char* Name(void* vehicle);
    static bool IsDestroyed(void* vehicle);
    static bool IsActive(void* vehicle);
    static void* Ai(void* vehicle);
    static void* AiPursuit(void* ai);
    static void* AiPersonalTarget(void* ai);
    static void* AiVehicle(void* ai);
    static bool IsPoliceAi(void* ai);
    static bool SetRacerBustedGoal(
        void* simable, void* pursuitAi);
    static bool CommitRacerBust(void* vehicle);
};

}  // namespace cpa::nfs
