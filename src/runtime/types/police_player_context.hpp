#pragma once

#include <cstddef>
#include <cstdint>

namespace cpa {

struct SPolicePlayerFrameContext
{
    void* m_pSimable = nullptr;
    void* m_pVehicle = nullptr;
    bool m_bPoliceVehicle = false;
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

}  // namespace cpa
