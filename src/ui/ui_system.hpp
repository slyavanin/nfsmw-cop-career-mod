#pragma once
#include "platform/sdk.hpp"

#include "ui/controls/menu_controls.hpp"
#include "ui/dialogs/frontend_dialog.hpp"
#include <NFSMODSDK/Game.MW05/Frontend/FEngPackage.h>
#include "ui/feng/feng_screen_factory_registry.hpp"
#include "ui/frontend/frontend_system.hpp"
#include "ui/hud/hud_system.hpp"
#include "ui/language/language.hpp"

namespace cpa
{
// Owns UI controllers for the process lifetime. Native packages, screens and
// widgets remain game-owned. CGame connects listeners after all systems exist.
class CUISystem final
{
    nfs::CGameLanguage m_language;
    nfs::CFEngScreenFactoryRegistry m_screenFactories;
    runtime::CMenuControls m_controls;
    nfs::CFrontendDialog m_dialogs;
    CFrontendSystem m_frontend;
    runtime::CHudSystem m_hud;

public:
    CUISystem() = default;
    CUISystem(const CUISystem&) = delete;
    CUISystem& operator=(const CUISystem&) = delete;

    nfs::CGameLanguage* const pLanguage = &m_language;
    nfs::CFEngScreenFactoryRegistry* const pScreenFactories = &m_screenFactories;
    runtime::CMenuControls* const pControls = &m_controls;
    nfs::CFrontendDialog* const pDialogs = &m_dialogs;
    CFrontendSystem* const pFrontend = &m_frontend;
    runtime::CHudSystem* const pHUD = &m_hud;

    // Resolves by name at each operation; never caches a native package pointer.
    nfs::CFEngPackage GetPackage(const char* name) const
    {
        return nfs::CFEngPackage(name);
    }
};
} // namespace cpa
