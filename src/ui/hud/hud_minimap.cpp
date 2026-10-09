#include "ui/hud/hud_minimap.hpp"
#include "platform/mw05/types.hpp"

#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
namespace
{
constexpr std::uint32_t kBlueCycleEnd = 2u;
constexpr std::uint32_t kRedCycleBegin = 4u;
constexpr std::uint32_t kRedCycleEnd = 6u;

using TSetUIObjectColor = void(CPA_CDECL*)(native::FEObject*, std::uint32_t);

constexpr std::uint32_t kPatrolColor = 0xFFCCCCCCu;
constexpr std::uint32_t kPursuitBlue = 0xFF0000FFu;
constexpr std::uint32_t kPursuitRed = 0xFFA00000u;
} // namespace

CHudMinimap::CHudMinimap(native::HudMinimap* pNativeMinimap) :
    m_pNativeMinimap(pNativeMinimap)
{
}

bool CHudMinimap::IsValid() const
{
    if (!GameMemory::IsReadable(m_pNativeMinimap, game::layout::HudMinimapColorCycle + sizeof(std::uint32_t)))
    {
        return false;
    }
    return *reinterpret_cast<void* const*>(m_pNativeMinimap) == reinterpret_cast<void*>(GameMemory::Rebase(
               game::address::vtable::HudMinimap
           ));
}

native::HudMinimap* CHudMinimap::GetNativeObject() const
{
    return IsValid() ? m_pNativeMinimap : nullptr;
}

native::FEObject* CHudMinimap::GetPlayerMarker(EPlayerMinimapMarker marker) const
{
    if (!IsValid())
    {
        return nullptr;
    }
    const std::size_t offset = marker == ePMM_Overlay
                                   ? game::layout::HudMinimapPlayerMarkerOverlay
                                   : game::layout::HudMinimapPlayerMarker;
    native::FEObject* pMarker = game::GetField<native::FEObject*>(m_pNativeMinimap, offset);
    return GameMemory::IsReadable(pMarker) ? pMarker : nullptr;
}

std::uint32_t CHudMinimap::GetColorCycle() const
{
    return IsValid() ? game::GetField<std::uint32_t>(m_pNativeMinimap, game::layout::HudMinimapColorCycle) : 0u;
}

void CHudMinimap::UpdatePoliceVehicle(native::IVehicle* pVehicle, bool bypassPursuitVisibilityGate) const
{
    using UpdateFn = void(CPA_THISCALL*)(native::HudMinimap*, native::IVehicle*);
    const auto update = reinterpret_cast<UpdateFn>(GameMemory::Rebase(
        game::address::function::UpdateMinimapPoliceVehicle
    ));
    if (!bypassPursuitVisibilityGate)
    {
        update(m_pNativeMinimap, pVehicle);
        return;
    }

    // Native marker gates at 579E48h, 579EE5h and before 579FE3h read this byte.
    // Restore the exact previous value immediately after this drawing call.
    auto& showAll = *reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::global::MinimapShowAllPolice));
    const auto saved = showAll;
    showAll = 1;
    update(m_pNativeMinimap, pVehicle);
    showAll = saved;
}

bool CHudMinimap::SetPolicePlayerState(EPolicePlayerMinimapState state)
{
    if (!IsValid())
    {
        return false;
    }
    const std::uint32_t color = ResolvePolicePlayerColor(state, GetColorCycle());
    const bool bPrimaryStyled = SetMarkerColor(GetPlayerMarker(ePMM_Primary), color);
    const bool bOverlayStyled = SetMarkerColor(GetPlayerMarker(ePMM_Overlay), color);
    return bPrimaryStyled || bOverlayStyled;
}

std::uint32_t CHudMinimap::ResolvePolicePlayerColor(EPolicePlayerMinimapState state, std::uint32_t nColorCycle)
{
    if (state != ePPMS_Pursuit)
    {
        return kPatrolColor;
    }
    if (nColorCycle <= kBlueCycleEnd)
    {
        return kPursuitBlue;
    }
    if (nColorCycle >= kRedCycleBegin && nColorCycle <= kRedCycleEnd)
    {
        return kPursuitRed;
    }
    return kPatrolColor;
}

bool CHudMinimap::SetMarkerColor(native::FEObject* pMarker, std::uint32_t color) const
{
    if (!GameMemory::IsReadable(pMarker))
    {
        return false;
    }
    const auto setColor = reinterpret_cast<TSetUIObjectColor>(GameMemory::Rebase(
        game::address::function::SetUiObjectColor
    ));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<void*>(setColor)))
    {
        return false;
    }
    setColor(pMarker, color);
    return true;
}
} // namespace cpa::nfs
