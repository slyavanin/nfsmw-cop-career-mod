#pragma once
#include "platform/sdk.hpp"

#include <NFSMODSDK/Game.MW05/Vehicle/VehicleInstance.h>

#include <cstddef>
#include <cstdint>

namespace cpa
{
struct SPolicePlayerFrameContext
{
    CVehicle m_vehicle;
    bool m_bPoliceRole = false;
    bool m_bDrivingSessionActive = false;
    bool m_bLoading = false;
    bool m_bFreeroam = false;
    bool m_bRaceActive = false;
};

struct SPolicePlayerCoreCapabilities
{
    bool m_bFindInterface = false;
    bool m_bCopManagerUpdate = false;
    bool m_bCopManagerAddVehicle = false;
    bool m_bHudTick = false;

    bool IsReady() const;
};
} // namespace cpa
