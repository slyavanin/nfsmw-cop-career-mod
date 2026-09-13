#pragma once

#include "core/vector3.hpp"
#include "nfs/mw05/types.hpp"
#include <cstdint>

namespace cpa::nfs::detail
{
// Implementation-only native access. Public callers use IVehicleView.
class VehicleAccess final
{
public:
    static NFSPluginSDK::MW05::IVehicle* Find(NFSPluginSDK::MW05::ISimable* simable);
    static void* FindInterface(NFSPluginSDK::MW05::IVehicle* vehicle, std::uintptr_t handleFunction);
    static const Vector3* Position(NFSPluginSDK::MW05::IVehicle* vehicle);
    static float AbsoluteSpeed(NFSPluginSDK::MW05::IVehicle* vehicle);
    static bool Heading(NFSPluginSDK::MW05::IVehicle* vehicle, Vector3* heading);
    static bool SetGlare(NFSPluginSDK::MW05::IVehicle* vehicle, std::uint32_t light, bool enabled);
    static bool SetPoliceLightChannels(NFSPluginSDK::MW05::IVehicle* vehicle, std::uint32_t channels, bool enabled);
    static void SetPoliceLights(NFSPluginSDK::MW05::IVehicle* vehicle, bool enabled);
    static const char* Name(NFSPluginSDK::MW05::IVehicle* vehicle);
    // Borrowed string in the current game's language encoding.
    static const char* DisplayName(NFSPluginSDK::MW05::IVehicle* vehicle);
    static bool IsDestroyed(NFSPluginSDK::MW05::IVehicle* vehicle);
    static bool IsActive(NFSPluginSDK::MW05::IVehicle* vehicle);
    static NFSPluginSDK::MW05::IVehicleAI* Ai(NFSPluginSDK::MW05::IVehicle* vehicle);
    static NFSPluginSDK::MW05::IPursuit* AiPursuit(NFSPluginSDK::MW05::IVehicleAI* ai);
    static NFSPluginSDK::MW05::AITarget* AiPersonalTarget(NFSPluginSDK::MW05::IVehicleAI* ai);
    static NFSPluginSDK::MW05::IVehicle* AiVehicle(NFSPluginSDK::MW05::IVehicleAI* ai);
    static bool IsPoliceAi(NFSPluginSDK::MW05::IVehicleAI* ai);
    static bool IsPoliceName(const char* szVehicleName);
    static bool ForceStopOn(NFSPluginSDK::MW05::IVehicle* vehicle);
    static bool ForceStopOn(NFSPluginSDK::MW05::IVehicle* vehicle, std::uint32_t stopType);
    static bool CommitRacerBust(NFSPluginSDK::MW05::IVehicle* vehicle);
};
} // namespace cpa::nfs::detail
