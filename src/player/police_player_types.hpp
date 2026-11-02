#pragma once

#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Vehicle/VehicleInterfaceHandles.h>

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa
{
using SPolicePlayerInterfaces = nfs::VehicleInterfaceHandles;

struct SPolicePlayerDiagnostics
{
    bool m_bPursuitAIExposed = false;
    bool m_bAttachableExposed = false;
    bool m_bNativeAttachablePreserved = false;
    bool m_bPerpetratorSuppressed = false;
    bool m_bPursuitSightSynchronized = false;
    bool m_bUnsafeAiRosterOwnershipLogged = false;
    bool m_bOffenderPursuitIsolationFailureLogged = false;
    bool m_bSoundRegistrationFailed = false;
    DWORD m_dwNextSoundRegistrationAttempt = 0;
    native::IActivity* m_pRejectedSoundActivity = nullptr;
    void* m_pRejectedSoundVehicle = nullptr;
    void* m_pRejectedSoundSimable = nullptr;
};

struct SPolicePlayerLights
{
    native::IVehicle* m_pVehicle = nullptr;
    std::uint32_t m_nActiveChannels = 0u;
};
} // namespace cpa
