#pragma once

#include <cstddef>
#include <cstdint>

namespace cpa {

struct SPoliceSuspectSnapshot
{
    void* m_pTransientSimable = nullptr;
    void* m_pResolvedSimable = nullptr;
    static constexpr std::size_t kVehicleNameCapacity = 32;
    char m_szVehicleName[kVehicleNameCapacity]{};
    int m_nRaceIndex = -1;
    float m_fPositionX = 0.0f;
    float m_fPositionY = 0.0f;
    float m_fPositionZ = 0.0f;
    bool m_bHasPosition = false;
    bool m_bWasInSight = false;
    bool m_bWasEngaged = false;
};

}  // namespace cpa
