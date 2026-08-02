#pragma once

#include "nfs/icon_scroller_menu_framework.hpp"
#include "nfs/main_menu_framework.hpp"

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
        TLog pLog);
    void OnIconResourceReady();
    bool IsRegistered() const
    {
        return m_nItem != CMainMenuFramework::InvalidItem;
    }
    bool HasPoliceCareerIntent() const
    {
        return m_bPoliceCareerIntent;
    }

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
    bool SwitchToCareerSubMenu();
    void Log(const char* szMessage) const;

    CMainMenuFramework* m_pFramework = nullptr;
    CIconScrollerMenuFramework* m_pSubMenuFramework = nullptr;
    TLog m_pLog = nullptr;
    CMainMenuFramework::TItemHandle m_nItem =
        CMainMenuFramework::InvalidItem;
    bool m_bPoliceCareerIntent = false;
    bool m_bCareerSwitchPending = false;
    bool m_bSubMenuPresentationLogged = false;
};

} // namespace cpa::nfs
