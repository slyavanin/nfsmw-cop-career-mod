#pragma once
#include "frontend/frontend_listener.hpp"
#include "frontend/icon_option.hpp"
#include "frontend/grid_menu.hpp"
#include "frontend/fe_package.hpp"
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
#include "hud/menu_toggle.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/quick_race_options.hpp"
#include "platform/mw05/native.hpp"
#include "pursuit/pursuit_target.hpp"

#include <cstddef>
#include <cstdint>
#include <array>
#include <list>
#include <windows.h>

namespace cpa::nfs
{
struct CarSelectEntry;
}

namespace cpa::runtime
{
enum class BossOperationResult;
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

    // Call from live menu callbacks after their native contracts are validated.
    // AddOption transfers the allocated options to the native menu.
    nfs::IconOptionView CreateMenuIconOption(std::uint32_t icon, std::uint32_t label, std::uint32_t auxiliary);
    nfs::GridMenuOptionView CreateGridMenuOption(std::uint32_t icon, std::uint32_t language);
    bool InitializeMenuToggles();
    // Native toggle-list screens only, during their build callback. HUD copies
    // the descriptor; repeated IDs share a binding. The screen owns the widget.
    bool AddMenuToggle(void* screen, const MenuToggle& toggle);
    // Source belongs to package; the linked clone is owned by that package.
    bool CloneMenuObjectAfter(nfs::FEPackageView package, nfs::FEObjectView source, std::uint32_t name);

    // CFrontendDialog validates arguments and factory signatures before calling,
    // then retains literal text until the requested package is ready.
    std::uint32_t CreateOkDialog(const char* ownerPackage, const char* text, std::uint32_t okResponse, std::uint32_t dismissResponse);
    std::uint32_t CreateYesNoDialog(const char* ownerPackage, const char* text,
                                  std::uint32_t yesResponse, std::uint32_t noResponse, std::uint32_t dismissResponse);

    // Replaces the catalog and clears its selection pointer; allocation failure
    // leaves an empty list. Native menu contracts must already be validated.
    bool ReplaceCarSelectCatalog(void* screen, const nfs::CarSelectEntry* entries, std::size_t count);

    bool AppendActionSettingsRow(void* screen, std::uint32_t labelHash, int channel);
    void UpdateActionSettingsRows(void* screen, std::size_t count);
    void RedrawActionSettings(void* screen);

    CPoliceHUD& GetHud()
    {
        return m_hud;
    }

    const CPoliceHUD& GetHud() const
    {
        return m_hud;
    }

    HudState& GetState()
    {
        return m_hudState;
    }

    const HudState& GetState() const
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

    bool ShowBossOperationBriefing(CHudWidgetArray& hud);
    bool ShowBossOperationResult(CHudWidgetArray& hud, BossOperationResult result);
    bool ShowPoliceRaceDefeat(CHudWidgetArray& hud);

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
    struct MenuToggleBinding
    {
        MenuToggle descriptor;
        std::array<std::uintptr_t, nfs::mw05::quick_race_options::VirtualCount> vtable{};
    };
    static void CPA_FASTCALL OnMenuToggleReact(void* option, void*, const char*, std::uint32_t message);
    static void CPA_FASTCALL OnMenuToggleRefresh(void* option, void*);
    MenuToggleBinding* FindMenuToggle(void* option);
    // Stable storage outlives all native options; no screen/widget pointers retained.
    std::list<MenuToggleBinding> m_menuToggles;
    std::array<std::uintptr_t, nfs::mw05::quick_race_options::VirtualCount> m_menuToggleVtable{};
    bool m_menuTogglesReady = false;

    void AppendBackupCountdownToHudText(char* text, int textCapacity, native::IPursuit* pursuit) const;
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
    bool BuildPoliceHudPanelText(char* text, int textCapacity, const PursuitTargetContext** displayedTarget);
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
