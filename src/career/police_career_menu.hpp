#pragma once

#include "nfs/icon_scroller_menu_framework.hpp"
#include "career/frontend_career.hpp"
#include "nfs/main_menu_framework.hpp"
#include "career/police_career_profile.hpp"

namespace cpa::career
{

// Police-specific client of nfs::CMainMenuFramework. It owns only the route intent
// and delegates all MainMenu construction/presentation to the framework.
class CPoliceCareerMenu final
{
public:
    using TLog = void(*)(const char* szMessage);

    bool Register(
        nfs::CMainMenuFramework& framework,
        nfs::CIconScrollerMenuFramework& subMenuFramework,
        CPoliceCareerProfile& profile,
        CFrontendCareer& frontendCareer,
        TLog pLog);
    void OnIconResourceReady();
    void OnMainMenuPackageStartup();
    bool IsRegistered() const
    {
        return m_nItem != nfs::CMainMenuFramework::InvalidItem;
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
        const nfs::CMainMenuFramework::SAction& action);
    static void Notify(
        void* pContext,
        const nfs::CMainMenuFramework::SNotification& notification);
    static bool IsPoliceSubMenuActive(void* pContext);
    static bool ActivateSubMenuItem(
        void* pContext,
        const nfs::CIconScrollerMenuFramework::SAction& action);
    static void PresentSubMenu(
        void* pContext,
        const nfs::CIconScrollerMenuFramework::SPresentation& presentation);
    static void NotifySubMenu(
        void* pContext, std::uint32_t nMessage,
        void* pObject, std::uint32_t nParam1,
        std::uint32_t nParam2);
    bool OnActivate(
        const nfs::CMainMenuFramework::SAction& action);
    void OnNotify(
        const nfs::CMainMenuFramework::SNotification& notification);
    bool OnActivateSubMenuItem(
        const nfs::CIconScrollerMenuFramework::SAction& action);
    void OnPresentSubMenu(
        const nfs::CIconScrollerMenuFramework::SPresentation& presentation);
    void OnNotifySubMenu(std::uint32_t nMessage);
    bool OpenPoliceMotorPool();
    bool EnterNativeCareerFrontendMode();
    bool SwitchToPoliceBranch();
    void SwitchToRacerBranch();
    void RefreshLocalizedText();
    void Log(const char* szMessage) const;

    nfs::CMainMenuFramework* m_pFramework = nullptr;
    nfs::CIconScrollerMenuFramework* m_pSubMenuFramework = nullptr;
    CPoliceCareerProfile* m_pProfile = nullptr;
    CFrontendCareer* m_pFrontendCareer = nullptr;
    TLog m_pLog = nullptr;
    nfs::CMainMenuFramework::TItemHandle m_nItem =
        nfs::CMainMenuFramework::InvalidItem;
    bool m_bPoliceCareerIntent = false;
    bool m_bCareerSwitchPending = false;
    bool m_bSubMenuPresentationLogged = false;
    bool m_bPrologueWarningOpen = false;
    char m_szEntryLabel[32] = "Police";
    char m_szMenuTitle[64] = "Police menu";
    char m_szContinueLabel[64] = "Continue";
    char m_szMotorPoolLabel[64] = "Motor Pool";
    char m_szExperienceLabel[64] = "Experience:";
    char m_szRankLabel[64] = "Rank:";
    char m_szNextRankLabel[64] = "To rank (XP):";
    char m_szPrologueWarning[256] =
        "Complete the main Career prologue in the current profile first.";
};

} // namespace cpa::career
