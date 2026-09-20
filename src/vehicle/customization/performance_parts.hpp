#pragma once

#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/addresses.hpp"

namespace cpa::nfs
{
// Physics upgrade order in the supported MW05 executable.
enum class PerformancePartType : int
{
    Tires, Brakes, Suspension, Transmission, Engine, Induction, Nitrous
};

inline int PerformancePackageCount(PerformancePartType type)
{
    switch (type)
    {
    case PerformancePartType::Brakes:
    case PerformancePartType::Transmission:
    case PerformancePartType::Engine:
        return 4;
    default:
        return 3;
    }
}

inline bool PerformanceMenuType(int menu, PerformancePartType& type)
{
    // CustomizePerformance::Setup, 0x7B91E6 / jump table 0x7B9700.
    constexpr PerformancePartType types[] = {
        PerformancePartType::Engine, PerformancePartType::Transmission,
        PerformancePartType::Suspension, PerformancePartType::Nitrous,
        PerformancePartType::Tires, PerformancePartType::Brakes, PerformancePartType::Induction
    };
    if (menu < 0x201 || menu > 0x207) { return false; }
    type = types[menu - 0x201];
    return true;
}

// Borrowed SelectablePart and CarCustomizeManager; never retained across screens.
inline bool ReadPerformancePackage(void* manager, const void* part, PerformancePartType& type, int& level)
{
    if (!GameMemory::IsReadable(part, 0x2C) || !GameMemory::IsReadable(manager, 0x18)) { return false; }
    const auto* bytes = static_cast<const unsigned char*>(part);
    const int nativeType = *reinterpret_cast<const int*>(bytes + 0x18);
    // Junkman is a separate reward, not a regular performance package.
    if (!bytes[0x1C] || bytes[0x28] || nativeType < 0 || nativeType > 6) { return false; }
    const int upgradeLevel = *reinterpret_cast<const int*>(bytes + 0x14);
    if (upgradeLevel < 0 || upgradeLevel >= 7) { return false; }
    type = static_cast<PerformancePartType>(nativeType);
    if (!upgradeLevel) { level = 0; return true; }
    using GetMaxLevel = int(CPA_CDECL*)(void*, PerformancePartType);
    const auto getMaxLevel = GameMemory::RebasedFunction<GetMaxLevel>(game::address::function::GetPhysicsUpgradeMaxLevel);
    const int maximum = getMaxLevel(static_cast<unsigned char*>(manager) + 8, type);
    if (maximum <= 0 || maximum > PerformancePackageCount(type) || upgradeLevel > maximum) { return false; }
    // Same normalization as GetPerformancePartsList (0x7AF964) and Setup
    // (0x7B93E0): the first package of a fast car may already be Pro/Super Pro.
    level = upgradeLevel + PerformancePackageCount(type) - maximum;
    return true;
}
} // namespace cpa::nfs
