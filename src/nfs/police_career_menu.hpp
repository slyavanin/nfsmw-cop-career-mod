#pragma once

#include "nfs/icon_scroller_menu_framework.hpp"
#include "nfs/frontend_career.hpp"
#include "nfs/main_menu_framework.hpp"
#include "nfs/police_career_profile.hpp"

namespace cpa::nfs
{

// Police-specific client of CMainMenuFramework. It owns only the route intent
// and delegates all MainMenu construction/presentation to the framework.
class CPoliceCareerMenu final
{
public:
    using TLog = void(*)(const char* szMessage);

    bool Register(
        CMainMenuFramework& framework,
        CIconScrollerMenuFramework& subMenuFramework,
        CPoliceCareerProfile& profile,
        CFrontendCareer& frontendCareer,
        TLog pLog);
    void OnIconResourceReady();
    void OnMainMenuPackageStartup();
    void OnMotorPoolRefresh(void* pCarSelect = nullptr);
    bool IsRegistered() const
    {
        return m_nItem != CMainMenuFramework::InvalidItem;
    }
    bool HasPoliceCareerIntent() const
    {
        return m_bPoliceCareerIntent;
    }
    bool HasActivePoliceCareer() const
    {
        return m_bPoliceCareerIntent && m_pProfile &&
            m_pProfile->HasActivePoliceProfile();
    }
    void RefreshActiveProfile();

private:
    static bool Activate(
        void* pContext,
        const CMainMenuFramework::SAction& action);
    static void Notify(
        void* pContext,
        const CMainMenuFramework::SNotification& notification);
    static bool IsPoliceSubMenuActive(void* pContext);
    static bool ActivateSubMenuItem(
        void* pContext,
        const CIconScrollerMenuFramework::SAction& action);
    static void PresentSubMenu(
        void* pContext,
        const CIconScrollerMenuFramework::SPresentation& presentation);
    static void NotifySubMenu(
        void* pContext, std::uint32_t nMessage,
        void* pObject, std::uint32_t nParam1,
        std::uint32_t nParam2);
    bool OnActivate(
        const CMainMenuFramework::SAction& action);
    void OnNotify(
        const CMainMenuFramework::SNotification& notification);
    bool OnActivateSubMenuItem(
        const CIconScrollerMenuFramework::SAction& action);
    void OnPresentSubMenu(
        const CIconScrollerMenuFramework::SPresentation& presentation);
    void OnNotifySubMenu(std::uint32_t nMessage);
    bool OpenPoliceMotorPool();
    bool EnterNativeCareerFrontendMode();
    bool SwitchToPoliceBranch();
    void SwitchToRacerBranch();
    void RefreshLocalizedText();
    void Log(const char* szMessage) const;

    CMainMenuFramework* m_pFramework = nullptr;
    CIconScrollerMenuFramework* m_pSubMenuFramework = nullptr;
    CPoliceCareerProfile* m_pProfile = nullptr;
    CFrontendCareer* m_pFrontendCareer = nullptr;
    TLog m_pLog = nullptr;
    CMainMenuFramework::TItemHandle m_nItem =
        CMainMenuFramework::InvalidItem;
    bool m_bPoliceCareerIntent = false;
    bool m_bCareerSwitchPending = false;
    bool m_bSubMenuPresentationLogged = false;
    bool m_bMotorPoolPresentationLogged = false;
    bool m_bPrologueWarningOpen = false;
    char m_szEntryLabel[32] = "Police";
    char m_szMenuTitle[64] = "Police menu";
    char m_szContinueLabel[64] = "Continue";
    char m_szMotorPoolLabel[64] = "Motor Pool";
    char m_szCaseLabel[64] = "Cases:";
    char m_szRankLabel[64] = "Rank:";
    char m_szVehicleLabel[64] = "Vehicles:";
    char m_szArrestsLabel[64] = "Arrests:";
    char m_szServicePointsLabel[64] = "Points:";
    char m_szPrologueWarning[256] =
        "Complete the main Career prologue in the current profile first.";
};

} // namespace cpa::nfs
