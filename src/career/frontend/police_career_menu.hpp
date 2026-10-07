#pragma once

#include <cstddef>

#include "frontend/icon_scroller_menu_framework.hpp"
#include "career/frontend/frontend_career.hpp"
#include "frontend/main_menu_framework.hpp"
#include "career/police_career_profile.hpp"

namespace cpa
{
enum class ResourceLoadResult;
}

namespace cpa::career
{
// Police-specific client of nfs::CMainMenuFramework. It owns only the route intent
// and delegates all MainMenu construction/presentation to the framework.
class CPoliceCareerMenu final
{
public:
    using TLog = void (*)(const char* szMessage);

    bool Register(
        nfs::CMainMenuFramework& framework,
        nfs::CIconScrollerMenuFramework& subMenuFramework,
        CPoliceCareerProfile& profile,
        CFrontendCareer& frontendCareer,
        TLog pLog
    );
    void OnIconResourceLoadCompleted(ResourceLoadResult result);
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
        return m_bPoliceCareerIntent && m_pProfile && m_pProfile->HasActivePoliceProfile();
    }

    void RefreshActiveProfile();

private:
    using InputDisposition = nfs::CMainMenuFramework::InputDisposition;
    static InputDisposition Activate(void* pContext, const nfs::CMainMenuFramework::SAction& action);
    static void Notify(void* pContext, const nfs::CMainMenuFramework::SNotification& notification);
    static bool IsPoliceSubMenuActive(void* pContext);
    static bool ActivateSubMenuItem(void* pContext, const nfs::CIconScrollerMenuFramework::SAction& action);
    static void PresentSubMenu(void* pContext, const nfs::CIconScrollerMenuFramework::SPresentation& presentation);
    static void NotifySubMenu(
        void* pContext,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    using StockCareerTransition = void(CPA_THISCALL*)(
        void* pOption,
        const char* szPackageName,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    void BeginCareerTransition(const nfs::CMainMenuFramework::SAction& action, StockCareerTransition transition);
    void RequestPrologueWarning(const char* packageName);
    InputDisposition OnActivate(const nfs::CMainMenuFramework::SAction& action);
    void OnNotify(const nfs::CMainMenuFramework::SNotification& notification);
    bool OnActivateSubMenuItem(const nfs::CIconScrollerMenuFramework::SAction& action);
    void OnPresentSubMenu(const nfs::CIconScrollerMenuFramework::SPresentation& presentation);
    void OnNotifySubMenu(std::uint32_t nMessage);
    bool OpenPoliceMotorPool();
    bool OpenSummary();
    bool ShowSummaryPage();
    void AdvanceSummaryPage();
    void BuildSummaryPage();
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
    nfs::CMainMenuFramework::TItemHandle m_nItem = nfs::CMainMenuFramework::InvalidItem;
    bool m_bPoliceCareerIntent = false;
    bool m_bCareerSwitchPending = false;
    bool m_bSubMenuPresentationLogged = false;
    bool m_bPrologueWarningOpen = false;
    bool m_bSummaryOpen = false;
    std::size_t m_nSummaryPage = 0u;
    static constexpr std::size_t kEntryLabelCapacity = 32;
    char m_szEntryLabel[kEntryLabelCapacity] = "Police";
    static constexpr std::size_t kMenuTitleCapacity = 64;
    char m_szMenuTitle[kMenuTitleCapacity] = "Police menu";
    static constexpr std::size_t kContinueLabelCapacity = 64;
    char m_szContinueLabel[kContinueLabelCapacity] = "Continue";
    static constexpr std::size_t kMotorPoolLabelCapacity = 64;
    char m_szMotorPoolLabel[kMotorPoolLabelCapacity] = "Motor Pool";
    static constexpr std::size_t kSummaryLabelCapacity = 64;
    char m_szSummaryLabel[kSummaryLabelCapacity] = "Summary";
    static constexpr std::size_t kSummaryTextCapacity = 1024;
    char m_szSummaryText[kSummaryTextCapacity]{};
    static constexpr std::size_t kExperienceLabelCapacity = 64;
    char m_szExperienceLabel[kExperienceLabelCapacity] = "Experience:";
    static constexpr std::size_t kRankLabelCapacity = 128;
    char m_szRankLabel[kRankLabelCapacity] = "Rank:";
    static constexpr std::size_t kNextRankLabelCapacity = 64;
    char m_szNextRankLabel[kNextRankLabelCapacity] = "To rank (XP):";
    static constexpr std::size_t kPrologueWarningCapacity = 256;
    char m_szPrologueWarning[kPrologueWarningCapacity] =
    "Complete the main Career prologue in the current profile first.";
};
} // namespace cpa::career
