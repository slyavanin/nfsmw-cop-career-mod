#pragma once
#include "frontend/frontend_listener.hpp"
#include "pursuit/arrest_listener.hpp"
#include "player/player_listener.hpp"
#include "race/race_listener.hpp"
#include "hud/race_results.hpp"

#include "platform/mw05/types.hpp"

#include "hud/ability_key_patcher.hpp"
#include "hud/police_hud.hpp"
#include "hud/hud_state.hpp"
#include "hud/hud_minimap.hpp"
#include "hud/hud_widgets.hpp"
#include "platform/mw05/native.hpp"
#include "pursuit/pursuit_target.hpp"

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa::runtime
{
using PursuitTargetContext = PursuitTarget;
using nfs::CHudMinimap;
using nfs::CHudWidgetArray;

// Owns police HUD presentation, pending package activation and ability key patches.
class CHudSystem final : public nfs::IRaceResultsListener,
public IFrontendListener,
public IPoliceArrestListener,
public IPolicePlayerListener,
public IRaceListener
{
public:
    CHudSystem() = default;
    void OnMinimapUpdatePolice(native::HudMinimap* minimap, native::IVehicle* vehicle);
    bool OnMinimapRacerIsActive(native::IVehicle* vehicle);
    CHudSystem(const CHudSystem&) = delete;
    CHudSystem& operator=(const CHudSystem&) = delete;

    CPoliceHUD& Hud()
    {
        return m_hud;
    }

    const CPoliceHUD& Hud() const
    {
        return m_hud;
    }

    HudState& State()
    {
        return m_hudState;
    }

    const HudState& State() const
    {
        return m_hudState;
    }

    CHudWidgetArray GetWidgets(native::HudWidgetArray* object) const
    {
        return CHudWidgetArray(object);
    }

    CHudMinimap GetMinimap(native::HudMinimap* object) const
    {
        return CHudMinimap(object);
    }

    void ClearTargetStatus()
    {
        m_hud.GetState().m_szStatusText[0] = '\0';
    }

    void ResetRacePanelClock()
    {
        m_racePanelTick = 0;
    }

    void OnRaceResultsRefreshed() override;
    void OnFrontendPackageReady(const char* name) override;

    void OnServiceFrontendOpening() override
    {
        m_hud.HideCustomTargetPanel();
    }

    void OnPoliceArrestRecorded(const PoliceArrestEvent& event) override;
    void OnPolicePlayerBindingStarted() override;
    void OnPolicePlayerDetached() override;
    void OnRaceIntervalStarted() override;
    void OnPoliceRaceResult(const PoliceRaceResultEvent& event) override;
    void SetPolicePlayerMinimapClassification(bool enabled);
    void PrepareNativeTick();
    void SynchronizePursuitBoard(CHudWidgetArray& hud);
    // False while arrest feedback is using the HUD; defer the results handoff.
    bool UpdatePresentation(CHudWidgetArray& hud);
    void* OnHudPackageLoad(void* manager, const char* packageName, std::uint32_t category);
    void OnMinimapTick(native::HudMinimap* self, void* player);

private:
    bool UpdateRacePanel();
    PoliceRacePanel m_raceResult{};
    bool m_hasRaceResult = false;
    DWORD m_racePanelElapsed = 0;
    DWORD m_racePanelTick = 0;
    std::uint32_t m_raceStartingExperience = 0;
    native::GRaceParameters* m_panelEvent = nullptr;
    char m_raceNames[16][96]{};

    void InstallAbilityKeyPatches();
    void ApplyPolicePlayerMinimapStyle(CHudMinimap& minimap);
    void LogFocusedTarget(const PursuitTargetContext* target);
    bool BuildPoliceHudPanelText(char* text, int textCapacity, PursuitTargetContext** displayedTarget);
    void UpdatePoliceHudPanel(CHudWidgetArray& hud);
    void UpdateNativePolicePursuitBoardModel(CHudWidgetArray& hud);
    void ApplyPursuitHud(CHudWidgetArray& hud);
    bool ActivatePoliceHudPackage(void* manager, std::uint32_t category);
    void TryActivatePendingPoliceHud();

    hooks::AbilityKeyPatcher m_abilityKeyPatcher;
    CPoliceHUD m_hud;
    void* m_pendingPoliceHudManager = nullptr;
    std::uint32_t m_pendingPoliceHudCategory = game::hud::ResourceCategory;
    bool m_policeHudDeferredLogged = false;
    HudState m_hudState;
    DWORD m_lastMinimapLogAt = 0;
};
} // namespace cpa::runtime
