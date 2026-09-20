#include "vehicle/customization/performance_parts.hpp"
#include "platform/mw05/native.hpp"
namespace cpa::nfs
{
bool SelectablePartView::ReadPerformanceUpgrade(
PerformancePartType& type, int& upgradeLevel) const
{
    if (!GameMemory::IsReadable(m_part, 0x2C))
        return false;
    const int nativeType = game::Field<int>(m_part, 0x18);
    if (
    !game::Field<std::uint8_t>(m_part, 0x1C) || game::Field<std::uint8_t>(m_part, 0x28) || nativeType < 0 ||
    nativeType > 6)
        return false;
    const int value = game::Field<int>(m_part, 0x14);
    if (value < 0 || value >= 7)
        return false;
    type = static_cast<PerformancePartType>(nativeType);
    upgradeLevel = value;
    return true;
}
bool CarCustomizeManagerView::ReadPerformancePackage(
SelectablePartView part, PerformancePartType& type, int& level) const
{
    if (!GameMemory::IsReadable(m_manager, 0x18))
        return false;
    int upgradeLevel = 0;
    if (!part.ReadPerformanceUpgrade(type, upgradeLevel))
        return false;
    if (!upgradeLevel)
    {
        level = 0;
        return true;
    }
    using GetMaxLevel = int(CPA_CDECL*)(void*, PerformancePartType);
    const auto get = GameMemory::RebasedFunction<GetMaxLevel>(game::address::function::GetPhysicsUpgradeMaxLevel);
    const int maximum = get(reinterpret_cast<std::uint8_t*>(m_manager) + 8, type);
    if (maximum <= 0 || maximum > PerformancePackageCount(type) || upgradeLevel > maximum)
        return false;
    // Native GetPerformancePartsList/Setup normalize against the vehicle's maximum.
    level = upgradeLevel + PerformancePackageCount(type) - maximum;
    return true;
}
} // namespace cpa::nfs
