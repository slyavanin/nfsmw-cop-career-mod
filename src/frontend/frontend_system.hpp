#pragma once

#include "core/listeners.hpp"
#include "frontend/frontend_listener.hpp"

#include "career/frontend/police_career_menu.hpp"
#include "frontend/feng_package.hpp"
#include "frontend/feng_screen_factory_registry.hpp"
#include "frontend/frontend_dialog.hpp"
#include "frontend/icon_scroller_menu_framework.hpp"
#include "frontend/language.hpp"
#include "frontend/main_menu_framework.hpp"
#include "race/frontend/quick_race_options.hpp"

namespace cpa
{
// Owns frontend controllers; package views are resolved for each UI operation.
class CFrontendSystem final
{
    nfs::CMainMenuFramework m_mainMenu;
    nfs::CIconScrollerMenuFramework m_iconScroller;
    career::CPoliceCareerMenu m_careerMenu;
    nfs::CFEngScreenFactoryRegistry m_screenFactories;
    nfs::CFrontendDialog m_dialog;
    nfs::CQuickRaceOptions m_quickRaceOptions;
    nfs::CGameLanguage m_language;
    Listeners<IFrontendListener> m_listeners;

public:
    CFrontendSystem() = default;

    void AddListener(IFrontendListener* listener)
    {
        m_listeners.AddListener(listener);
    }

    void RemoveListener(IFrontendListener* listener)
    {
        m_listeners.RemoveListener(listener);
    }

    CFrontendSystem(const CFrontendSystem&) = delete;
    CFrontendSystem& operator=(const CFrontendSystem&) = delete;

    nfs::CFrontendDialog* const pDialog = &m_dialog;
    nfs::CGameLanguage* const pLanguage = &m_language;
    nfs::CFEngScreenFactoryRegistry* const pScreenFactories = &m_screenFactories;

    nfs::CMainMenuFramework& GetMainMenuFramework()
    {
        return m_mainMenu;
    }

    career::CPoliceCareerMenu& GetPoliceCareerMenu()
    {
        return m_careerMenu;
    }

    nfs::CIconScrollerMenuFramework& GetIconScrollerMenuFramework()
    {
        return m_iconScroller;
    }

    nfs::CFEngPackage GetPackage(const char* name) const
    {
        return nfs::CFEngPackage(name);
    }

    bool OnPackageStartup(void* package, void* gameInterface);
    bool InstallQuickRaceRoleOption();
};
} // namespace cpa
