#pragma once

#include "platform/mw05/types.hpp"

#include <cstddef>
#include <cstdint>

namespace cpa
{
struct SPoliceSuspectSnapshot
{
    native::ISimable* m_pTransientSimable = nullptr;
    native::ISimable* m_pResolvedSimable = nullptr;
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
} // namespace cpa
