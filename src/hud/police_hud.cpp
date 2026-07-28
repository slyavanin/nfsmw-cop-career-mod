#include "hud/police_hud.hpp"

#include "nfs/hud_minimap.hpp"
#include "nfs/hud_widgets.hpp"

namespace cpa
{
CPoliceHUD::CPoliceHUD() = default;

void CPoliceHUD::Reset()
{
    m_state = {};
}

bool CPoliceHUD::SetPoliceMinimapEnabled(bool bEnabled)
{
    if (m_state.m_bPoliceMinimapEnabled == bEnabled)
    {
        return false;
    }
    m_state.m_bPoliceMinimapEnabled = bEnabled;
    if (!bEnabled)
    {
        m_state.m_bMinimapStyleLogged = false;
    }
    return true;
}

bool CPoliceHUD::ApplyPoliceMinimapStyle(
    nfs::CHudMinimap& minimap,
    bool bPursuitActive)
{
    if (!m_state.m_bPoliceMinimapEnabled)
    {
        return false;
    }
    return minimap.SetPolicePlayerState(
        bPursuitActive
            ? nfs::ePPMS_Pursuit
            : nfs::ePPMS_Patrol);
}

void CPoliceHUD::HidePlayerPursuitMeters(
    nfs::CHudWidgetArray& hud)
{
    hud.GetBustedMeter().HideAndReset();
    hud.GetGetAwayMeter().Hide();
}

bool CPoliceHUD::RequestMessage(
    nfs::CHudWidgetArray& hud,
    const char* szText)
{
    return hud.GetGenericMessage().
        Request(szText);
}

SPoliceHUDState& CPoliceHUD::GetState()
{
    return m_state;
}

} // namespace cpa
