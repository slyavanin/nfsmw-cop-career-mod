#pragma once

#include "core/vector3.hpp"
#include <cstdint>

namespace cpa::nfs::detail {

// Implementation-only native access. Public callers use IVehicleView.
class VehicleAccess final {
public:
    static void* Find(void* simable);
    static void* FindInterface(
        void* vehicle, std::uintptr_t handleFunction);
    static const Vector3* Position(void* vehicle);
    static float AbsoluteSpeed(void* vehicle);
    static bool Heading(void* vehicle, Vector3* heading);
    static bool SetGlare(
        void* vehicle, std::uint32_t light, bool enabled);
    static bool SetPoliceLightChannels(
        void* vehicle, std::uint32_t channels, bool enabled);
    static void SetPoliceLights(void* vehicle, bool enabled);
    static const char* Name(void* vehicle);
    // Borrowed string in the current game's language encoding.
    static const char* DisplayName(void* vehicle);
    static bool IsDestroyed(void* vehicle);
    static bool IsActive(void* vehicle);
    static void* Ai(void* vehicle);
    static void* AiPursuit(void* ai);
    static void* AiPersonalTarget(void* ai);
    static void* AiVehicle(void* ai);
    static bool IsPoliceAi(void* ai);
    static bool IsPoliceName(const char* szVehicleName);
    static bool ForceStopOn(void* vehicle);
    static bool ForceStopOn(
        void* vehicle, std::uint32_t stopType);
    static bool CommitRacerBust(void* vehicle);
};

}  // namespace cpa::nfs::detail
