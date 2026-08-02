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
    bool PrepareMotorPoolResourceRegistration();
    void OnMotorPoolResourceReady();
    void OnMainMenuPackageStartup();
    void OnMotorPoolRefresh();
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
    bool PrepareMotorPoolFactoryAlias();
    void RestoreMotorPoolFactoryAlias();
    bool SwitchToPoliceBranch();
    void SwitchToRacerBranch();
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
    void* m_pMotorPoolFactoryRecord = nullptr;
    const char* m_szStockMotorPoolFactoryName = nullptr;
};

} // namespace cpa::nfs
