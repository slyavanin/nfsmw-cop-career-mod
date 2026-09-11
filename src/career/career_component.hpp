#pragma once

#include "career/frontend_career.hpp"
#include "career/police_career_menu.hpp"
#include "career/police_career_profile.hpp"
#include "nfs/icon_scroller_menu_framework.hpp"
#include "nfs/main_menu_framework.hpp"
#include "resources/lzc_resource_loader.hpp"

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa {
struct SPoliceConfiguration;
struct SPoliceHookState;
}

namespace cpa::runtime {

using cpa::career::CFrontendCareer;
using cpa::nfs::CMainMenuFramework;
using cpa::career::CPoliceCareerMenu;
using cpa::career::CPoliceCareerProfile;
using cpa::nfs::CIconScrollerMenuFramework;

// Owns the police profile, frontend menus, garage integration and resource loader.
class CareerComponent final {
public:
    CareerComponent(
        void (*log)(const char*),
        const SPoliceConfiguration& config,
        const SPoliceHookState& hooks);
    CareerComponent(const CareerComponent&) = delete;
    CareerComponent& operator=(const CareerComponent&) = delete;

    CFrontendCareer& FrontendCareer() { return m_frontendCareer; }
    CFrontendCareer const& FrontendCareer() const { return m_frontendCareer; }
    CMainMenuFramework& MainMenuFramework() { return m_mainMenuFramework; }
    CMainMenuFramework const& MainMenuFramework() const { return m_mainMenuFramework; }
    CPoliceCareerMenu& PoliceCareerMenu() { return m_policeCareerMenu; }
    CPoliceCareerMenu const& PoliceCareerMenu() const { return m_policeCareerMenu; }
    CPoliceCareerProfile& PoliceCareerProfile() { return m_policeCareerProfile; }
    CPoliceCareerProfile const& PoliceCareerProfile() const { return m_policeCareerProfile; }
    CIconScrollerMenuFramework& IconScrollerMenuFramework() { return m_iconScrollerMenuFramework; }
    CIconScrollerMenuFramework const& IconScrollerMenuFramework() const { return m_iconScrollerMenuFramework; }
    CLzcResourceLoader& LzcResourceLoader() { return m_lzcResourceLoader; }
    CLzcResourceLoader const& LzcResourceLoader() const { return m_lzcResourceLoader; }
    bool& LzcResourceLoaderInstalled() { return m_lzcResourceLoaderInstalled; }
    bool const& LzcResourceLoaderInstalled() const { return m_lzcResourceLoaderInstalled; }

    bool OnFEPackageStartup(
        void* package, void* gameInterface);
    void OnCarSelectRefresh(void* self);
    void OnCarSelectNotify(
        void* self, std::uint32_t message,
        void* object, std::uint32_t param1,
        std::uint32_t param2);

private:
    void (*m_log)(const char*);
    const SPoliceConfiguration& m_config;
    const SPoliceHookState& m_hooks;

    CFrontendCareer m_frontendCareer;
    CMainMenuFramework m_mainMenuFramework;
    CPoliceCareerMenu m_policeCareerMenu;
    CPoliceCareerProfile m_policeCareerProfile;
    CIconScrollerMenuFramework m_iconScrollerMenuFramework;
    CLzcResourceLoader m_lzcResourceLoader;
    bool m_lzcResourceLoaderInstalled = false;
};

}  // namespace cpa::runtime
