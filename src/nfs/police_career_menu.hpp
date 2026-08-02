#pragma once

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
    bool OnActivate(
        const CMainMenuFramework::SAction& action);
    void OnNotify(
        const CMainMenuFramework::SNotification& notification);
    bool SwitchToCareerSubMenu();
    void Log(const char* szMessage) const;

    CMainMenuFramework* m_pFramework = nullptr;
    TLog m_pLog = nullptr;
    CMainMenuFramework::TItemHandle m_nItem =
        CMainMenuFramework::InvalidItem;
    bool m_bPoliceCareerIntent = false;
    bool m_bCareerSwitchPending = false;
};

} // namespace cpa::nfs
