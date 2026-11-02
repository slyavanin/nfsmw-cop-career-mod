#include <NFSMODSDK/Game.MW05/Frontend/FrontendDatabase.h>
#include "platform/logger.hpp"
#include <NFSMODSDK/Game.MW05/Frontend/LanguageAbi.h>
#include <NFSMODSDK/Game.MW05/Career/CareerMenuAbi.h>
#include "career/frontend/police_career_menu.hpp"
#include "game/game.hpp"

#include <cstddef>
#include "career/career_constants.hpp"
#include <NFSMODSDK/Game.MW05/Constants.h>
#include <NFSMODSDK/Game.MW05/Layouts.h>
#include <NFSMODSDK/Game.MW05/Addresses.h>
#include "career/frontend/police_garage.hpp"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cwchar>
#include <cstring>

#include "career/police_career.hpp"
#include "career/police_fleet.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Frontend/FEngPackage.h>
#include "ui/dialogs/frontend_dialog.hpp"
#include "resource/lzc_resource_loader.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::career
{
namespace
{
using CareerMenuProfile = mw05::abi::CareerMenu;
// Keep Summary pages within five body lines in the native dialog.
constexpr std::size_t kSummaryOverviewPages = 2u;
constexpr std::size_t kSummaryRanksPerPage = 2u;
constexpr char kMainMenuSubPackage[] = "MainMenu_Sub.fng";
constexpr char kCareerCarSelectPackage[] = "Car_Select.fng";
// The active language ID is read by 0x0057E6F0. The descriptor table at
// 0x008F40F8 assigns RUSSIAN ID 13. Never feed Russian bytes to English.bin.
constexpr std::uintptr_t kActiveLanguage = mw05::address::global::ActiveLanguage;
constexpr std::uintptr_t kActiveCharacterMap = mw05::address::global::ActiveCharacterMap;
constexpr std::uintptr_t kEncodeFrontendText = mw05::address::function::EncodeFrontendText;

bool HasCompletedRacerPrologue()
{
    unsigned bin = 0u;
    return nfs::FrontendDatabase::Get().GetUserProfile().ReadCurrentBin(bin) && bin <= kLastBlacklistBin;
}

// Recovered from the MainMenu_Sub.fng ObjD records adjacent to the three
// stock value nodes. Replacing these direct text nodes keeps the change local
// to the Police variant instead of altering Russian.bin globally.

template <typename TFunction>
TFunction GetRebasedFunction(std::uintptr_t nPreferredAddress)
{
    return reinterpret_cast<TFunction>(g_pGame->pPlatform->pMemory->Rebase(nPreferredAddress));
}
} // namespace

bool CPoliceCareerMenu::Register(
    nfs::CMainMenuFramework& framework,
    nfs::CIconScrollerMenuFramework& subMenuFramework,
    CPoliceCareerProfile& profile,
    CFrontendCareer& frontendCareer,
    TLog pLog
)
{
    if (IsRegistered())
    {
        return m_pFramework == &framework;
    }
    m_pFramework = &framework;
    m_pSubMenuFramework = &subMenuFramework;
    m_pProfile = &profile;
    m_pFrontendCareer = &frontendCareer;
    m_pLog = pLog;
    nfs::CMainMenuFramework::SItemDescriptor descriptor{};
    descriptor.szId = "police_career";
    descriptor.nIconHash = CareerMenuProfile::PoliceCareerIconHash;
    descriptor.nLanguageHash = CareerMenuProfile::CareerLanguageHash;
    descriptor.nInsertAfterIconHash = CareerMenuProfile::StockCareerIconHash;
    descriptor.szSelectedLabel = m_szEntryLabel;
    descriptor.pSelectedLabel = [](void* context) -> const char*
    {
        return static_cast<CPoliceCareerMenu*>(context)->m_szEntryLabel;
    };
    descriptor.pContext = this;
    descriptor.pActivate = &Activate;
    descriptor.pNotify = &Notify;
    if (!framework.RegisterItem(descriptor, &m_nItem))
    {
        m_pFramework = nullptr;
        m_pSubMenuFramework = nullptr;
        m_pProfile = nullptr;
        m_pFrontendCareer = nullptr;
        m_nItem = nfs::CMainMenuFramework::InvalidItem;
        NFSLogError("Police Career could not register its MainMenu item");
        return false;
    }

    const nfs::CIconScrollerMenuFramework::SItemDescriptor subItems[] = {
        {
            "continue_police_career",
            CareerMenuProfile::ContinueCareerIconHash,
            0u,
            CareerMenuProfile::ContinueLanguageHash,
            0u,
            m_szContinueLabel,
            this,
            &ActivateSubMenuItem,
        },
        {
            "police_career_summary",
            CareerMenuProfile::NewCareerIconHash,
            0u,
            0u,
            0u,
            m_szSummaryLabel,
            this,
            &ActivateSubMenuItem,
        },
        {
            "load_police_career",
            CareerMenuProfile::LoadCareerIconHash,
            0u,
            0u,
            0u,
            m_szMotorPoolLabel,
            this,
            &ActivateSubMenuItem,
        },
        {"police_career_hide_rap_sheet", CareerMenuProfile::RapSheetIconHash, 0u, 0u, 0u, nullptr, nullptr, nullptr, true},
    };
    nfs::CIconScrollerMenuFramework::SMenuDescriptor subMenu{};
    subMenu.szId = "police_career_submenu";
    subMenu.szPackageName = kMainMenuSubPackage;
    subMenu.pContext = this;
    subMenu.pIsActive = &IsPoliceSubMenuActive;
    subMenu.pPresent = &PresentSubMenu;
    subMenu.pNotify = &NotifySubMenu;
    subMenu.szTitle = m_szMenuTitle;
    subMenu.nTitleObjectHash1 = CareerMenuProfile::TitleObjectHash1;
    subMenu.nTitleObjectHash2 = CareerMenuProfile::TitleObjectHash2;
    subMenu.pItems = subItems;
    subMenu.nItemCount = sizeof(subItems) / sizeof(subItems[0]);
    if (!subMenuFramework.RegisterMenu(subMenu))
    {
        m_pFramework = nullptr;
        m_pSubMenuFramework = nullptr;
        m_pProfile = nullptr;
        m_pFrontendCareer = nullptr;
        NFSLogError("Police Career could not register its MainMenu_Sub variant");
        return false;
    }
    NFSLog("Police Career registered with the MainMenu framework");
    return true;
}

void CPoliceCareerMenu::OnIconResourceLoadCompleted(ResourceLoadResult result)
{
    if (result == ResourceLoadResult::AllocationFailed)
    {
        NFSLogError("Police Career icon allocation failed; refreshing fallback presentation");
    }
    if (m_pFramework)
    {
        m_pFramework->RefreshTexturePresentation(CareerMenuProfile::PoliceCareerIconHash);
    }
}

void CPoliceCareerMenu::OnMainMenuPackageStartup()
{
    RefreshLocalizedText();
    m_bPrologueWarningOpen = false;
    m_bSummaryOpen = false;
    m_nSummaryPage = 0u;
    RefreshActiveProfile();
    if (!g_pGame->pCareer->HasPoliceCareerIntent() && !m_bCareerSwitchPending)
    {
        return;
    }

    // MainMenu_Sub can be constructed once before its native options are
    // linked. In that early pass the variant deliberately remains untouched,
    // so its notification hook cannot observe the following PAD_BACK. A new
    // MainMenu.fng startup is the authoritative native signal that the route
    // has returned. Finalize the branch and pending-transition state here so
    // selecting Police again invokes the stock Career handler instead of
    // consuming the input as a duplicate activation.
    g_pGame->pCareer->RestoreRacerBranch();
    g_pGame->pCareer->SetPoliceCareerIntent(false);
    m_bCareerSwitchPending = false;
    m_bSubMenuPresentationLogged = false;
    NFSLog("Police menu return finalized at MainMenu package startup");
}

void CPoliceCareerMenu::RefreshActiveProfile()
{
    if (m_pProfile)
    {
        m_pProfile->RefreshFromActiveUserProfile();
    }
}

CPoliceCareerMenu::InputDisposition CPoliceCareerMenu::Activate(
    void* pContext,
    const nfs::CMainMenuFramework::SAction& action
)
{
    return pContext ? static_cast<CPoliceCareerMenu*>(pContext)->OnActivate(action) : InputDisposition::ContinueNative;
}

void CPoliceCareerMenu::Notify(void* pContext, const nfs::CMainMenuFramework::SNotification& notification)
{
    if (pContext)
    {
        static_cast<CPoliceCareerMenu*>(pContext)->OnNotify(notification);
    }
}

bool CPoliceCareerMenu::IsPoliceSubMenuActive(void* pContext)
{
    return pContext && g_pGame->pCareer->HasPoliceCareerIntent();
}

bool CPoliceCareerMenu::ActivateSubMenuItem(void* pContext, const nfs::CIconScrollerMenuFramework::SAction& action)
{
    return pContext ? static_cast<CPoliceCareerMenu*>(pContext)->OnActivateSubMenuItem(action) : false;
}

void CPoliceCareerMenu::PresentSubMenu(
    void* pContext,
    const nfs::CIconScrollerMenuFramework::SPresentation& presentation
)
{
    if (pContext)
    {
        static_cast<CPoliceCareerMenu*>(pContext)->OnPresentSubMenu(presentation);
    }
}

void CPoliceCareerMenu::NotifySubMenu(void* pContext, std::uint32_t nMessage, void*, std::uint32_t, std::uint32_t)
{
    if (pContext)
    {
        static_cast<CPoliceCareerMenu*>(pContext)->OnNotifySubMenu(nMessage);
    }
}

CPoliceCareerMenu::InputDisposition CPoliceCareerMenu::OnActivate(const nfs::CMainMenuFramework::SAction& action)
{
    // PAD_ACCEPT and the resulting option BUTTON_PRESSED can both reach the
    // framework. One pending route is enough; this keeps activation idempotent.
    if (m_bPrologueWarningOpen)
    {
        return InputDisposition::Consumed;
    }
    if (m_bCareerSwitchPending)
    {
        // Do not prepare the route twice, but allow native PAD_ACCEPT ->
        // BUTTON_PRESSED processing to finish the permitted transition.
        return InputDisposition::ContinueNative;
    }
    if (!HasCompletedRacerPrologue())
    {
        RequestPrologueWarning(action.szPackageName);
        return InputDisposition::Consumed;
    }
    const auto pStockCareerReact = GetRebasedFunction<StockCareerTransition>(
        mw05::address::function::UIMainCareerOptionReact
    );
    if (!g_pGame->pPlatform->pMemory->IsExecutableAddress(reinterpret_cast<const void*>(pStockCareerReact)))
    {
        g_pGame->pCareer->SetPoliceCareerIntent(false);
        NFSLogError("Police Career transition failed: stock Career handler unavailable");
        return InputDisposition::Consumed;
    }
    if (!g_pGame->pCareer->PreparePoliceBranch())
    {
        g_pGame->pCareer->SetPoliceCareerIntent(false);
        m_bCareerSwitchPending = false;
        NFSLogError("Police Career transition failed: service car could not be selected");
        return InputDisposition::Consumed;
    }
    BeginCareerTransition(action, pStockCareerReact);
    return InputDisposition::ContinueNative;
}

void CPoliceCareerMenu::RequestPrologueWarning(const char* packageName)
{
    RefreshLocalizedText();
    nfs::OkDialog dialog;
    dialog.id = "police_career_prologue_warning";
    dialog.ownerPackage = packageName;
    dialog.text = m_szPrologueWarning;
    dialog.onOk = [this](void*) { m_bPrologueWarningOpen = false; };
    dialog.onDismiss = dialog.onOk;
    dialog.onInvalidated = [this] { m_bPrologueWarningOpen = false; };
    m_bPrologueWarningOpen = g_pGame->pUI->pDialogs->ShowOk(dialog).IsAccepted();
    NFSLog(
        m_bPrologueWarningOpen
            ? "Police Career blocked: prologue warning queued (native context dialog, OK)"
            : "Police Career blocked: prologue incomplete; warning dialog unavailable"
    );
}

void CPoliceCareerMenu::BeginCareerTransition(
    const nfs::CMainMenuFramework::SAction& action,
    StockCareerTransition transition
)
{
    if (m_pFramework)
    {
        m_pFramework->RememberItemFocusForNextStartup(m_nItem);
    }
    // UIMain performs the real ExitComplete route after this handler sets
    // mode 0x001/0x100. Intent must already be visible when the native
    // MainMenu_Sub factory runs; a second manual screen switch creates the
    // observed Career -> Police double transition.
    g_pGame->pCareer->SetPoliceCareerIntent(true);
    m_bCareerSwitchPending = true;
    transition(
        action.pOption,
        action.szPackageName,
        mw05::feng_message::ButtonPressed,
        action.pObject,
        action.nParam1,
        action.nParam2
    );
    NFSLog("Police Career selected through the MainMenu framework");
}

void CPoliceCareerMenu::OnNotify(const nfs::CMainMenuFramework::SNotification& notification)
{
    RefreshLocalizedText();
    const bool bAccept = notification.nMessage == mw05::feng_message::PadAccept || notification.nMessage ==
                         mw05::feng_message::ButtonPressed;
    if (notification.ePhase == nfs::CMainMenuFramework::ENotifyPhase::BeforeNative)
    {
        if ((bAccept && !notification.bThisItemSelected) || notification.nMessage == mw05::feng_message::PadBack)
        {
            g_pGame->pCareer->RestoreRacerBranch();
            g_pGame->pCareer->SetPoliceCareerIntent(false);
            m_bCareerSwitchPending = false;
        }
    }
}

bool CPoliceCareerMenu::OnActivateSubMenuItem(const nfs::CIconScrollerMenuFramework::SAction& action)
{
    g_pGame->pCareer->SetPoliceCareerIntent(true);
    if (!m_pProfile || !m_pProfile->IsInstalled())
    {
        NFSLogWarning("Police menu action blocked: native profile persistence is unavailable");
        return true;
    }

    const auto icon = g_pGame->pPlatform->pMemory->IsReadable(action.pOption, mw05::layout::IconOptionSize)
                          ? mw05::GetField<std::uint32_t>(action.pOption, mw05::layout::IconOptionIconHash)
                          : 0u;
    if (icon == CareerMenuProfile::ContinueCareerIconHash)
    {
        if (!m_pProfile->EnsureActivePoliceProfile())
        {
            NFSLogError("Police Continue blocked: Police branch could not be initialized");
            return true;
        }
        if (!g_pGame->pCareer->PreparePoliceBranch())
        {
            NFSLogError("Police Continue blocked: service car could not be selected");
            return true;
        }
        NFSLog("Police Continue delegated to the stock resume event");
        return false;
    }
    if (icon == CareerMenuProfile::NewCareerIconHash)
    {
        return OpenSummary();
    }
    if (icon == CareerMenuProfile::LoadCareerIconHash)
    {
        if (!m_pProfile->EnsureActivePoliceProfile())
        {
            NFSLogError("Police Motor Pool blocked: Police branch could not be initialized");
            return true;
        }
        if (!g_pGame->pCareer->PreparePoliceBranch())
        {
            NFSLogError("Police Motor Pool blocked: service car could not be selected");
            return true;
        }
        return OpenPoliceMotorPool();
    }
    return true;
}

void CPoliceCareerMenu::OnPresentSubMenu(const nfs::CIconScrollerMenuFramework::SPresentation& presentation)
{
    if (!presentation.szPackageName || lstrcmpiA(presentation.szPackageName, kMainMenuSubPackage) != 0)
    {
        return;
    }
    RefreshLocalizedText();
    m_bCareerSwitchPending = false;
    if (m_pProfile)
    {
        m_pProfile->RefreshFromActiveUserProfile();
    }
    RefreshLocalizedText();
    const bool bPoliceProfile = m_pProfile && m_pProfile->HasActivePoliceProfile();
    const auto policeState = bPoliceProfile ? m_pProfile->GetState() : CPoliceCareerProfile::SState{};
    const std::uint8_t nCurrentBin = policeState.GetServiceBin();
    const auto* const pRank = g_pGame->pCareer->pProgression->GetRankForBin(nCurrentBin);
    if (bPoliceProfile && !pRank)
    {
        return;
    }
    std::size_t nRank = 0u;
    const auto& ranks = g_pGame->pCareer->pProgression->GetRanks();
    for (std::size_t nIndex = 0u; nIndex < ranks.size(); ++nIndex)
    {
        if (&ranks[nIndex] == pRank)
        {
            nRank = nIndex + 1u;
            break;
        }
    }

    static constexpr std::size_t kExperienceCapacity = 64;
    char szExperience[kExperienceCapacity]{};
    static constexpr std::size_t kRankCapacity = 64;
    char szRank[kRankCapacity]{};
    static constexpr std::size_t kRemainingCapacity = 64;
    char szRemaining[kRemainingCapacity]{};
    if (bPoliceProfile)
    {
        wsprintfA(szExperience, "%lu XP", static_cast<unsigned long>(policeState.nExperience));
        wsprintfA(szRank, "%u/%u", static_cast<unsigned>(nRank), static_cast<unsigned>(ranks.size()));
        const auto remaining = g_pGame->pCareer->pProgression->GetExperienceToNextRank(policeState.nExperience);
        if (remaining != 0u)
        {
            wsprintfA(szRemaining, "%lu", static_cast<unsigned long>(remaining));
        }
        else
        {
            lstrcpynA(szRemaining, "MAX", sizeof(szRemaining));
        }
    }
    else
    {
        lstrcpynA(szExperience, "--", sizeof(szExperience));
        lstrcpynA(szRank, "--", sizeof(szRank));
        lstrcpynA(szRemaining, "--", sizeof(szRemaining));
    }

    auto package = g_pGame->pUI->GetPackage(kMainMenuSubPackage);
    const bool bExperienceLabel = package.SetTextNode(CareerMenuProfile::CareerLabelObjectHash, m_szExperienceLabel);
    const bool bRankLabel = package.SetLiteralTextNode(CareerMenuProfile::BountyLabelObjectHash, m_szRankLabel);
    const bool bNextRankLabel = package.SetTextNode(CareerMenuProfile::CashLabelObjectHash, m_szNextRankLabel);
    const bool bExperience = package.SetTextNode(CareerMenuProfile::CareerDataObjectHash, szExperience);
    const bool bRank = package.SetTextNode(CareerMenuProfile::BountyDataObjectHash, szRank);
    const bool bRemaining = package.SetTextNode(CareerMenuProfile::CashDataObjectHash, szRemaining);
    if (!m_bSubMenuPresentationLogged && bExperienceLabel && bRankLabel && bNextRankLabel && bExperience && bRank &&
        bRemaining)
    {
        m_bSubMenuPresentationLogged = true;
        NFSLog("Police menu title and profile statistics reached native FNG nodes");
    }
}

void CPoliceCareerMenu::OnNotifySubMenu(std::uint32_t nMessage)
{
    if (nMessage == mw05::feng_message::PadBack)
    {
        m_bSummaryOpen = false;
        m_nSummaryPage = 0u;
        g_pGame->pCareer->RestoreRacerBranch();
        g_pGame->pCareer->SetPoliceCareerIntent(false);
        m_bCareerSwitchPending = false;
        m_bSubMenuPresentationLogged = false;
        NFSLog("Police menu returned to MainMenu; Police Career intent cleared");
    }
}

bool CPoliceCareerMenu::OpenPoliceMotorPool()
{
    if (!EnterNativeCareerFrontendMode())
    {
        NFSLogWarning("Police Motor Pool blocked: native Career frontend mode unavailable");
        return true;
    }
    auto** const pManager = reinterpret_cast<void**>(g_pGame->pPlatform->pMemory->Rebase(
        mw05::address::global::FEngManager
    ));
    using TSwitchScreen = void(NFSMOD_THISCALL*)(
        void* pManager,
        const char* szPackageName,
        std::uint32_t nParam1,
        std::uint32_t nParam2,
        std::uint32_t nParam3
    );
    const auto pSwitchScreen = GetRebasedFunction<TSwitchScreen>(mw05::address::function::FEngSwitchScreen);
    if (!g_pGame->pPlatform->pMemory->IsReadable(pManager) || !*pManager || !g_pGame->pPlatform->pMemory->
        IsExecutableAddress(reinterpret_cast<const void*>(pSwitchScreen)))
    {
        NFSLogWarning("Police Motor Pool blocked: native screen switch unavailable");
        return true;
    }
    pSwitchScreen(*pManager, kCareerCarSelectPackage, 0u, 0u, 0u);
    NFSLog("Police vehicle selection switched to stock Car_Select.fng");
    return true;
}

bool CPoliceCareerMenu::OpenSummary()
{
    if (!m_pProfile || !m_pProfile->EnsureActivePoliceProfile())
    {
        NFSLogWarning("Police Summary blocked: Police branch is not initialized");
        return true;
    }
    m_pProfile->RefreshFromActiveUserProfile();
    m_nSummaryPage = 0u;
    m_bSummaryOpen = ShowSummaryPage();
    NFSLog(m_bSummaryOpen ? "Police Summary opened" : "Police Summary dialog unavailable");
    return true;
}

bool CPoliceCareerMenu::ShowSummaryPage()
{
    const auto& ranks = g_pGame->pCareer->pProgression->GetRanks();
    const std::size_t nPageCount = kSummaryOverviewPages + (ranks.size() + kSummaryRanksPerPage - 1u) /
                                   kSummaryRanksPerPage;
    if (m_nSummaryPage >= nPageCount)
    {
        return false;
    }
    BuildSummaryPage();
    nfs::OkDialog dialog;
    dialog.id = "police_career_summary";
    dialog.ownerPackage = kMainMenuSubPackage;
    dialog.text = m_szSummaryText;
    dialog.onOk = [this](void*) { AdvanceSummaryPage(); };
    dialog.onDismiss = dialog.onOk; // Preserve the existing close-to-next-page behavior.
    dialog.onInvalidated = [this] { m_bSummaryOpen = false; m_nSummaryPage = 0u; };
    return g_pGame->pUI->pDialogs->ShowOk(dialog).IsAccepted();
}

void CPoliceCareerMenu::AdvanceSummaryPage()
{
    if (!m_bSummaryOpen) return;
    ++m_nSummaryPage;
    if (ShowSummaryPage()) return;
    m_bSummaryOpen = false;
    m_nSummaryPage = 0u;
}

void CPoliceCareerMenu::BuildSummaryPage()
{
    m_szSummaryText[0] = '\0';
    if (!m_pProfile || !m_pProfile->HasActivePoliceProfile())
    {
        return;
    }
    const auto state = m_pProfile->GetState();
    const auto& ranks = g_pGame->pCareer->pProgression->GetRanks();
    const auto& currentRank = g_pGame->pCareer->pProgression->GetRankForExperience(state.nExperience);
    const bool russian = g_pGame->pUI->pLanguage->IsLanguage(mw05::frontend_language::Russian);
    std::size_t currentIndex = 0u;
    for (; currentIndex < ranks.size() && &ranks[currentIndex] != &currentRank; ++currentIndex)
    {
    }

    if (m_nSummaryPage == 0u)
    {
        const auto unlocked = g_pGame->pCareer->pFleet->GetUnlockedVehicleCount(state.GetServiceBin());
        const auto remaining = g_pGame->pCareer->pProgression->GetExperienceToNextRank(state.nExperience);
        if (russian)
        {
            wchar_t text[kSummaryTextCapacity]{};
            const auto* rankName = currentRank.russianDisplayName ? currentRank.russianDisplayName : L"--";
            if (remaining != 0u)
            {
                _snwprintf(
                    text,
                    kSummaryTextCapacity - 1u,
                    L"%ls\nЗвание: %u/%u\nОпыт: %lu XP\nДо следующего звания: %lu XP\nОткрыто машин: %u/%u",
                    rankName,
                    static_cast<unsigned>(currentIndex + 1u),
                    static_cast<unsigned>(ranks.size()),
                    static_cast<unsigned long>(state.nExperience),
                    static_cast<unsigned long>(remaining),
                    static_cast<unsigned>(unlocked),
                    static_cast<unsigned>(g_pGame->pCareer->pFleet->GetAvailableVehicleCount())
                );
            }
            else
            {
                _snwprintf(
                    text,
                    kSummaryTextCapacity - 1u,
                    L"%ls\nЗвание: %u/%u\nОпыт: %lu XP\nДостигнуто высшее звание\nОткрыто машин: %u/%u",
                    rankName,
                    static_cast<unsigned>(currentIndex + 1u),
                    static_cast<unsigned>(ranks.size()),
                    static_cast<unsigned long>(state.nExperience),
                    static_cast<unsigned>(unlocked),
                    static_cast<unsigned>(g_pGame->pCareer->pFleet->GetAvailableVehicleCount())
                );
            }
            g_pGame->pUI->pLanguage->EncodeText(text, m_szSummaryText, sizeof(m_szSummaryText));
        }
        else
        {
            const auto* rankName = currentRank.displayName ? currentRank.displayName : "--";
            if (remaining != 0u)
            {
                std::snprintf(
                    m_szSummaryText,
                    sizeof(m_szSummaryText),
                    "%s\nRank: %u/%u\nExperience: %lu XP\nTo next rank: %lu XP\nUnlocked cars: %u/%u",
                    rankName,
                    static_cast<unsigned>(currentIndex + 1u),
                    static_cast<unsigned>(ranks.size()),
                    static_cast<unsigned long>(state.nExperience),
                    static_cast<unsigned long>(remaining),
                    static_cast<unsigned>(unlocked),
                    static_cast<unsigned>(g_pGame->pCareer->pFleet->GetAvailableVehicleCount())
                );
            }
            else
            {
                std::snprintf(
                    m_szSummaryText,
                    sizeof(m_szSummaryText),
                    "%s\nRank: %u/%u\nExperience: %lu XP\nHighest rank reached\nUnlocked cars: %u/%u",
                    rankName,
                    static_cast<unsigned>(currentIndex + 1u),
                    static_cast<unsigned>(ranks.size()),
                    static_cast<unsigned long>(state.nExperience),
                    static_cast<unsigned>(unlocked),
                    static_cast<unsigned>(g_pGame->pCareer->pFleet->GetAvailableVehicleCount())
                );
            }
        }
        return;
    }

    if (m_nSummaryPage == 1u)
    {
        if (russian)
        {
            wchar_t text[kSummaryTextCapacity]{};
            _snwprintf(
                text,
                kSummaryTextCapacity - 1u,
                L"ПОГОНИ\nЗадержано: %lu\nУшло подозреваемых: %lu",
                static_cast<unsigned long>(state.nTotalArrests),
                static_cast<unsigned long>(state.nEscapedSuspects)
            );
            g_pGame->pUI->pLanguage->EncodeText(text, m_szSummaryText, sizeof(m_szSummaryText));
        }
        else
        {
            std::snprintf(
                m_szSummaryText,
                sizeof(m_szSummaryText),
                "PURSUITS\nArrests: %lu\nEscaped suspects: %lu",
                static_cast<unsigned long>(state.nTotalArrests),
                static_cast<unsigned long>(state.nEscapedSuspects)
            );
        }
        return;
    }

    const std::size_t first = (m_nSummaryPage - kSummaryOverviewPages) * kSummaryRanksPerPage;
    const std::size_t last = (first + kSummaryRanksPerPage < ranks.size())
                                 ? first + kSummaryRanksPerPage
                                 : ranks.size();
    if (russian)
    {
        wchar_t text[kSummaryTextCapacity]{};
        _snwprintf(
            text,
            kSummaryTextCapacity - 1u,
            L"ЗВАНИЯ %u-%u ИЗ %u",
            static_cast<unsigned>(first + 1u),
            static_cast<unsigned>(last),
            static_cast<unsigned>(ranks.size())
        );
        for (std::size_t index = first; index < last; ++index)
        {
            wchar_t line[192]{};
            _snwprintf(
                line,
                sizeof(line) / sizeof(line[0]) - 1u,
                L"\n%c %u. %ls\n    %lu XP",
                index <= currentIndex ? L'+' : L'-',
                static_cast<unsigned>(index + 1u),
                ranks[index].russianDisplayName,
                static_cast<unsigned long>(ranks[index].experienceRequired)
            );
            wcsncat(text, line, kSummaryTextCapacity - 1u - wcslen(text));
        }
        g_pGame->pUI->pLanguage->EncodeText(text, m_szSummaryText, sizeof(m_szSummaryText));
    }
    else
    {
        std::snprintf(
            m_szSummaryText,
            sizeof(m_szSummaryText),
            "RANKS %u-%u OF %u",
            static_cast<unsigned>(first + 1u),
            static_cast<unsigned>(last),
            static_cast<unsigned>(ranks.size())
        );
        for (std::size_t index = first; index < last; ++index)
        {
            char line[192]{};
            std::snprintf(
                line,
                sizeof(line),
                "\n%c %u. %s\n    %lu XP",
                index <= currentIndex ? '+' : '-',
                static_cast<unsigned>(index + 1u),
                ranks[index].displayName,
                static_cast<unsigned long>(ranks[index].experienceRequired)
            );
            strncat(m_szSummaryText, line, sizeof(m_szSummaryText) - 1u - strlen(m_szSummaryText));
        }
    }
}

bool CPoliceCareerMenu::EnterNativeCareerFrontendMode()
{
    const auto database = nfs::FrontendDatabase::Get();
    std::uint32_t nPreviousMode = 0;
    if (!database.ReadMenuMode(nPreviousMode))
    {
        return false;
    }
    // Police branch policy chooses the stock Career list, clearing dealer mode.
    const auto nMode = (nPreviousMode & ~(mw05::frontend_mode::StockMask | mw05::frontend_mode::CarDealer)) |
                       mw05::frontend_mode::MainMenuSubA;
    if (!database.SetMenuMode(nMode))
    {
        return false;
    }

    static constexpr std::size_t kLineCapacity = 128;
    char szLine[kLineCapacity]{};
    wsprintfA(szLine, "Police Motor Pool frontend mode normalized: %03X->%03X", nPreviousMode, nMode);
    NFSLog(szLine);
    return true;
}

void CPoliceCareerMenu::RefreshLocalizedText()
{
    // Submenu descriptors borrow these buffers; the main-menu label provider
    // returns the current text for an immediate copy by the framework.
    struct SText
    {
        char* buffer;
        int capacity;
        const char* english;
        const wchar_t* russian;
    };
    const auto rank = m_pProfile && m_pProfile->HasActivePoliceProfile()
                          ? &g_pGame->pCareer->pProgression->GetRankForExperience(m_pProfile->GetState().nExperience)
                          : nullptr;
    const SText texts[] = {
        {m_szEntryLabel, sizeof(m_szEntryLabel), "Police", L"Полиция"},
        {
            m_szPrologueWarning,
            sizeof(m_szPrologueWarning),
            "Complete the main Career prologue in the current profile first.",
            L"Сначала пройдите пролог основной карьеры в текущем профиле."
        },
        {m_szMenuTitle, sizeof(m_szMenuTitle), "Police menu", L"Меню полиции"},
        {m_szContinueLabel, sizeof(m_szContinueLabel), "Continue", L"Продолжить"},
        {m_szMotorPoolLabel, sizeof(m_szMotorPoolLabel), "Motor Pool", L"Автопарк"},
        {m_szSummaryLabel, sizeof(m_szSummaryLabel), "Summary", L"Сводка"},
        {m_szExperienceLabel, sizeof(m_szExperienceLabel), "Experience:", L"Опыт:"},
        {
            m_szRankLabel,
            sizeof(m_szRankLabel),
            rank ? rank->displayName : "Rank:",
            rank ? rank->russianDisplayName : L"Ранг:"
        },
        {m_szNextRankLabel, sizeof(m_szNextRankLabel), "To rank (XP):", L"До звания (XP):"},
    };
    for (const auto& text : texts)
    {
        lstrcpynA(text.buffer, text.english, text.capacity);
    }
    const auto language = reinterpret_cast<const std::uint32_t*>(g_pGame->pPlatform->pMemory->Rebase(kActiveLanguage));
    const auto map = reinterpret_cast<const void* const*>(g_pGame->pPlatform->pMemory->Rebase(kActiveCharacterMap));
    if (!g_pGame->pPlatform->pMemory->IsReadable(language, sizeof(*language)) || *language !=
        mw05::frontend_language::Russian || !g_pGame->pPlatform->pMemory->IsReadable(map, sizeof(*map)) || !g_pGame->
        pPlatform->pMemory->IsReadable(*map, mw05::layout::FrontendCharacterMapSize))
    {
        return;
    }

    // Native Unicode -> current language encoding, the inverse of the
    // conversion performed by FEngSetFormattedText. The wrapper is cdecl;
    // it delegates to the character-map thiscall method at 0x0056BE80.
    const auto code = reinterpret_cast<const std::uint8_t*>(g_pGame->pPlatform->pMemory->Rebase(kEncodeFrontendText));

    if (!g_pGame->pPlatform->pMemory->IsExecutableAddress(code) || !g_pGame->pPlatform->pMemory->IsReadable(
            code,
            sizeof(mw05::abi::Language::EncodeFrontendTextSignature)
        ) || std::memcmp(
            code,
            mw05::abi::Language::EncodeFrontendTextSignature,
            sizeof(mw05::abi::Language::EncodeFrontendTextSignature)
        ) != 0)
    {
        return;
    }
    using TEncode = bool(NFSMOD_CDECL*)(char*, int, const wchar_t*);
    const auto encode = reinterpret_cast<TEncode>(g_pGame->pPlatform->pMemory->Rebase(kEncodeFrontendText));
    for (const auto& text : texts)
    {
        static constexpr std::size_t kEncodedCapacity = 256;
        char encoded[kEncodedCapacity]{};
        if (encode(encoded, text.capacity - mw05::frontend_language::TerminatorReserve, text.russian))
        {
            lstrcpynA(text.buffer, encoded, text.capacity);
        }
    }
}

void CPoliceCareerMenu::NFSLog(const char* szMessage) const
{
    if (m_pLog && szMessage)
    {
        m_pLog(szMessage);
    }
}
} // namespace cpa::career
