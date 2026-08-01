#pragma once

#include <windows.h>

#include "nfs/feng_package.hpp"

namespace cpa::nfs
{
class CHudMinimap;
class CHudWidgetArray;
}

namespace cpa
{

struct SPoliceHUDPanelModel
{
    char m_szTarget[48]{};
    char m_szHeat[24]{};
    char m_szStatus[64]{};
};

struct SPoliceHUDState
{
    bool m_bPoliceMinimapEnabled = false;
    bool m_bMinimapStyleLogged = false;
    bool m_bPursuitBoardLogged = false;
    void* m_pTargetText = nullptr;
    void* m_pHeatText = nullptr;
    void* m_pStatusText = nullptr;
    void* m_pFallbackText = nullptr;
    float m_fFallbackOriginalX = 0.0f;
    float m_fFallbackOriginalY = 0.0f;
    bool m_bFallbackPositionCaptured = false;
    bool m_bTargetPanelVisible = false;
    bool m_bCustomPackageLogged = false;
    bool m_bFallbackLogged = false;
    char m_szTargetText[48]{};
    char m_szHeatText[24]{};
    char m_szStatusText[64]{};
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
    bool UpdateTargetPanel(
        nfs::CHudWidgetArray& hud,
        const SPoliceHUDPanelModel& model);
    void HideTargetPanel(
        nfs::CHudWidgetArray& hud);

    SPoliceHUDState& GetState();

private:
    void ForgetTargetPanel();
    bool ResolveCustomTextNodes(
        nfs::CFEText& target,
        nfs::CFEText& heat,
        nfs::CFEText& status);
    bool UpdateCustomTargetPanel(
        const SPoliceHUDPanelModel& model);
    bool UpdateFallbackTargetPanel(
        nfs::CHudWidgetArray& hud,
        const char* szText);
    void HideFallbackTargetPanel(
        nfs::CHudWidgetArray& hud);

    nfs::CFEngPackage m_package;
    SPoliceHUDState m_state;
};

} // namespace cpa
