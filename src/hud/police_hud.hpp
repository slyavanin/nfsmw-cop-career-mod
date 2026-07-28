#pragma once

#include <windows.h>

namespace cpa::nfs
{
class CHudMinimap;
class CHudWidgetArray;
}

namespace cpa
{

struct SPoliceHUDState
{
    bool m_bPoliceMinimapEnabled = false;
    bool m_bMinimapStyleLogged = false;
    bool m_bPursuitBoardLogged = false;
    DWORD m_dwNextPanelRefresh = 0;
    char m_szPanelText[64]{};
    DWORD m_dwNextTelemetry = 0;
    void* m_pLastDebugTarget = nullptr;
};

// Low-level presentation boundary for the stock HUD. No pursuit or race
// decision is made here; callers pass the already resolved presentation state.
class CPoliceHUD final
{
public:
    CPoliceHUD();

    void Reset();
    bool SetPoliceMinimapEnabled(bool bEnabled);
    bool ApplyPoliceMinimapStyle(
        nfs::CHudMinimap& minimap,
        bool bPursuitActive);
    void HidePlayerPursuitMeters(
        nfs::CHudWidgetArray& hud);
    bool RequestMessage(
        nfs::CHudWidgetArray& hud,
        const char* szText);

    SPoliceHUDState& GetState();

private:
    SPoliceHUDState m_state;
};

} // namespace cpa
