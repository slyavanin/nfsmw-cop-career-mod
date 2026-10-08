#pragma once

#include "core/listeners.hpp"
#include "ui/frontend/frontend_listener.hpp"

#include "ui/frontend/icon_scroller_menu_framework.hpp"
#include "ui/frontend/main_menu_framework.hpp"

namespace cpa
{
// Owns common menu controllers and synchronous package lifecycle notifications.
class CFrontendSystem final
{
    nfs::CMainMenuFramework m_mainMenu;
    nfs::CIconScrollerMenuFramework m_iconScroller;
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

    nfs::CMainMenuFramework& GetMainMenuFramework()
    {
        return m_mainMenu;
    }

    nfs::CIconScrollerMenuFramework& GetIconScrollerMenuFramework()
    {
        return m_iconScroller;
    }

    static bool IsServicePackage(const char* name);
    static bool IsServiceScreenActive();

    bool OnPackageStartup(void* package, void* gameInterface);
};
} // namespace cpa
