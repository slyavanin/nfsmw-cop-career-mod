#pragma once

#include <cstddef>

#include <windows.h>

#include <deque>
#include <string>

#include "frontend/feng_package.hpp"

namespace cpa::nfs
{
class CHudMinimap;
class CHudWidgetArray;
} // namespace cpa::nfs

namespace cpa
{
struct SPoliceHUDPanelModel
{
    bool m_bAssignedPursuitTarget = false;
    bool m_bRaceObjective = false;
    static constexpr std::size_t kTargetCapacity = 192;
    char m_szTarget[kTargetCapacity]{};
    static constexpr std::size_t kHeatCapacity = 24;
    char m_szHeat[kHeatCapacity]{};
    static constexpr std::size_t kStatusCapacity = 64;
    char m_szStatus[kStatusCapacity]{};
};

struct PoliceRacePanel
{
    static constexpr int RowCapacity = 8;
    int rowCount = 0;
    int selectedRow = -1;
    float arrestProgress = -1.0f;
    char title[96]{};
    char count[96]{};
    char action[192]{};
    char hint[96]{};
    char rows[RowCapacity][192]{};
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
    static constexpr std::size_t kTargetTextCapacity = 192;
    char m_szTargetText[kTargetTextCapacity]{};
    static constexpr std::size_t kHeatTextCapacity = 24;
    char m_szHeatText[kHeatTextCapacity]{};
    static constexpr std::size_t kStatusTextCapacity = 64;
    char m_szStatusText[kStatusTextCapacity]{};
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
    bool ApplyPoliceMinimapStyle(nfs::CHudMinimap& minimap, bool bPursuitActive);
    void HidePlayerPursuitMeters(nfs::CHudWidgetArray& hud);
    bool UpdateTargetPanel(nfs::CHudWidgetArray& hud, const SPoliceHUDPanelModel& model);
    bool UpdateRaceResults(const PoliceRacePanel& model);
    bool UpdateRacePanel(const PoliceRacePanel& model);
    void HideRacePanel();
    void SuppressStockRaceBoard();
    void RestoreStockRaceBoard();
    void HideTargetPanel(nfs::CHudWidgetArray& hud);
    // Pause entry can happen after HudWidgetArray has stopped ticking.
    void HideCustomTargetPanel();
    bool UpdatePursuitRequest(const char* target, const char* action);
    void HidePursuitRequest();
    static bool IsServicePackage(const char* name);
    static bool IsServiceScreenActive();
    void QueueArrestExperience(const char* vehicleName, std::uint32_t experience);
    void QueueServiceNotice(const char* text);
    // Returns true while an arrest notice is queued or still being displayed.
    bool ShowArrestExperience(nfs::CHudWidgetArray& hud);
    void ClearArrestExperience();

    SPoliceHUDState& GetState();

private:
    void ForgetTargetPanel();
    nfs::CFEngPackage m_package;
    SPoliceHUDState m_state;
    bool m_raceBoardHidden = false;
    std::deque<std::string> m_arrestNotices;
    DWORD m_arrestNoticeAt = 0u;
    bool m_arrestNoticeVisible = false;
    bool m_arrestNoticeWaiting = false;
};
} // namespace cpa
