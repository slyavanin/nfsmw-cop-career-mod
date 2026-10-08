#pragma once
#include "platform/mw05/types.hpp"

#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/addresses.hpp"

namespace cpa::nfs
{
// Physics upgrade order in the supported MW05 executable.
enum class PerformancePartType : int
{
    Tires,
    Brakes,
    Suspension,
    Transmission,
    Engine,
    Induction,
    Nitrous
};

inline int GetPerformancePackageCount(PerformancePartType type)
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

inline bool GetPerformanceMenuType(int menu, PerformancePartType& type)
{
    // CustomizePerformance::Setup, 0x7B91E6 / jump table 0x7B9700.
    constexpr PerformancePartType types[] = {
        PerformancePartType::Engine,
        PerformancePartType::Transmission,
        PerformancePartType::Suspension,
        PerformancePartType::Nitrous,
        PerformancePartType::Tires,
        PerformancePartType::Brakes,
        PerformancePartType::Induction
    };
    if (menu < 0x201 || menu > 0x207)
    {
        return false;
    }
    type = types[menu - 0x201];
    return true;
}

class SelectablePartView final
{
public:
    explicit SelectablePartView(const native::SelectablePart* part) :
        m_part(part)
    {
    }

    explicit SelectablePartView(native::SelectablePart* part) :
        m_part(part),
        m_writable(part)
    {
    }

    bool ReadPrice(int& price) const;
    // Changes this live selection/cart record; a later native recalculation uses VehiclePrices.
    bool SetPrice(int price) const;
    bool ReadPerformanceUpgrade(PerformancePartType& type, int& upgradeLevel) const;

private:
    const native::SelectablePart* m_part;
    native::SelectablePart* m_writable = nullptr;
};

class CarCustomizeManagerView final
{
public:
    explicit CarCustomizeManagerView(native::CarCustomizeManager* manager) :
        m_manager(manager)
    {
    }

    bool ReadPerformancePackage(SelectablePartView part, PerformancePartType& type, int& level) const;

private:
    native::CarCustomizeManager* m_manager;
};
} // namespace cpa::nfs
