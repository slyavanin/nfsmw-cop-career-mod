#include "career/police_career_menu.hpp"
#include "game/game.hpp"

#include <cstddef>
#include "career/constants/career_constants.hpp"
#include "nfs/mw05/constants.hpp"
#include "nfs/mw05/layouts.hpp"
#include "nfs/mw05/addresses.hpp"
#include "career/police_garage.hpp"

#include <windows.h>

#include <cstdint>
#include <cstring>

#include "campaign/police_career.hpp"
#include "campaign/police_fleet.hpp"
#include "core/game_memory.hpp"
#include "nfs/feng_package.hpp"
#include "nfs/frontend_dialog.hpp"
#include "nfs/mw05/native.hpp"

namespace cpa::career
{
namespace
{
constexpr char kMainMenuSubPackage[] = "MainMenu_Sub.fng";
constexpr char kCareerCarSelectPackage[] = "Car_Select.fng";
// The active language ID is read by 0x0057E6F0. The descriptor table at
// 0x008F40F8 assigns RUSSIAN ID 13. Never feed Russian bytes to English.bin.
constexpr std::uintptr_t kActiveLanguage = game::address::global::ActiveLanguage;
constexpr std::uintptr_t kActiveCharacterMap = game::address::global::ActiveCharacterMap;
constexpr std::uintptr_t kEncodeFrontendText = game::address::function::EncodeFrontendText;
constexpr std::uint32_t kDialogAccepted = nfs::CFrontendDialog::DismissedMessage;

bool HasCompletedRacerPrologue()
{
    const auto slot = reinterpret_cast<std::uint8_t**>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::global::FrontendDatabase
    ));
    if (!g_pGame->pPlatform->pMemory->IsReadable(slot, sizeof(*slot)) || !g_pGame->pPlatform->pMemory->IsReadable(
            *slot,
            game::layout::FrontendDatabaseUserProfile + sizeof(void*)
        ))
    {
        return false;
    }
    const auto profile = game::Field<std::uint8_t*>(*slot, game::layout::FrontendDatabaseUserProfile);
    if (!g_pGame->pPlatform->pMemory->IsReadable(profile, game::layout::UserProfileCurrentBin + 1u) || !profile[0])
    {
        return false;
    }
    // Stock frontend distinguishes introductory bin 16 at 0x005326EA and
    // 0x00561393. Bins 15..1 are Blacklist progression; 0 is completion.
    return profile[game::layout::UserProfileCurrentBin] <= kLastBlacklistBin;
}

constexpr std::uint32_t kPoliceCareerIconHash = 0x508D9F58u;
constexpr std::uint32_t kCareerLanguageHash = 0x5815A2B5u;
constexpr std::uint32_t kStockCareerIconHash = 0x03704F3Du;

constexpr std::uint32_t kContinueCareerIconHash = 0x12BB5EA2u;
constexpr std::uint32_t kNewCareerIconHash = 0x2C14AC23u;
constexpr std::uint32_t kLoadCareerIconHash = 0xC6A1A6E0u;
constexpr std::uint32_t kSaveCareerIconHash = 0x228B7E32u;
constexpr std::uint32_t kContinueLanguageHash = 0x8098A54Cu;
constexpr std::uint32_t kTitleObjectHash1 = 0x03C458C1u;
constexpr std::uint32_t kTitleObjectHash2 = 0xB5C74226u;
constexpr std::uint32_t kCareerDataObjectHash = 0x403063CAu;
constexpr std::uint32_t kBountyDataObjectHash = 0x322B18F9u;
constexpr std::uint32_t kCashDataObjectHash = 0x1930B057u;
// Recovered from the MainMenu_Sub.fng ObjD records adjacent to the three
// stock value nodes. Replacing these direct text nodes keeps the change local
// to the Police variant instead of altering Russian.bin globally.
constexpr std::uint32_t kCareerLabelObjectHash = 0x176B2D99u;
constexpr std::uint32_t kBountyLabelObjectHash = 0x72E7EA88u;
constexpr std::uint32_t kCashLabelObjectHash = 0x31B0D166u;

template <typename TFunction>
TFunction RebasedFunction(std::uintptr_t nPreferredAddress)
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
    descriptor.nIconHash = kPoliceCareerIconHash;
    descriptor.nLanguageHash = kCareerLanguageHash;
    descriptor.nInsertAfterIconHash = kStockCareerIconHash;
    descriptor.szSelectedLabel = m_szEntryLabel;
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
        Log("Police Career could not register its MainMenu item");
        return false;
    }

    const nfs::CIconScrollerMenuFramework::SItemDescriptor subItems[] = {
        {
            "continue_police_career",
            kContinueCareerIconHash,
            0u,
            kContinueLanguageHash,
            0u,
            m_szContinueLabel,
            this,
            &ActivateSubMenuItem,
        },
        {"new_police_career", kNewCareerIconHash, 0u, 0u, 0u, nullptr, nullptr, nullptr, true},
        {"load_police_career", kLoadCareerIconHash, 0u, 0u, 0u, m_szMotorPoolLabel, this, &ActivateSubMenuItem,},
        {"save_police_career", kSaveCareerIconHash, 0u, 0u, 0u, nullptr, this, nullptr,},
    };
    nfs::CIconScrollerMenuFramework::SMenuDescriptor subMenu{};
    subMenu.szId = "police_career_submenu";
    subMenu.szPackageName = kMainMenuSubPackage;
    subMenu.pContext = this;
    subMenu.pIsActive = &IsPoliceSubMenuActive;
    subMenu.pPresent = &PresentSubMenu;
    subMenu.pNotify = &NotifySubMenu;
    subMenu.szTitle = m_szMenuTitle;
    subMenu.nTitleObjectHash1 = kTitleObjectHash1;
    subMenu.nTitleObjectHash2 = kTitleObjectHash2;
    subMenu.pItems = subItems;
    subMenu.nItemCount = sizeof(subItems) / sizeof(subItems[0]);
    if (!subMenuFramework.RegisterMenu(subMenu))
    {
        m_pFramework = nullptr;
        m_pSubMenuFramework = nullptr;
        m_pProfile = nullptr;
        m_pFrontendCareer = nullptr;
        Log("Police Career could not register its MainMenu_Sub variant");
        return false;
    }
    Log("Police Career registered with the MainMenu framework");
    return true;
}

void CPoliceCareerMenu::OnIconResourceReady()
{
    if (m_pFramework)
    {
        m_pFramework->OnTextureResourceReady(kPoliceCareerIconHash);
    }
}

void CPoliceCareerMenu::OnMainMenuPackageStartup()
{
    RefreshLocalizedText();
    m_bPrologueWarningOpen = false;
    RefreshActiveProfile();
    if (!m_bPoliceCareerIntent && !m_bCareerSwitchPending)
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
    SwitchToRacerBranch();
    m_bPoliceCareerIntent = false;
    m_bCareerSwitchPending = false;
    m_bSubMenuPresentationLogged = false;
    Log("Police menu return finalized at MainMenu package startup");
}

void CPoliceCareerMenu::RefreshActiveProfile()
{
    if (m_pProfile)
    {
        m_pProfile->RefreshFromActiveUserProfile();
    }
}

bool CPoliceCareerMenu::Activate(void* pContext, const nfs::CMainMenuFramework::SAction& action)
{
    return pContext ? static_cast<CPoliceCareerMenu*>(pContext)->OnActivate(action) : false;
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
    return pContext && static_cast<CPoliceCareerMenu*>(pContext)->m_bPoliceCareerIntent;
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

bool CPoliceCareerMenu::OnActivate(const nfs::CMainMenuFramework::SAction& action)
{
    // PAD_ACCEPT and the resulting option BUTTON_PRESSED can both reach the
    // framework. One pending route is enough; this keeps activation idempotent.
    if (m_bPrologueWarningOpen)
    {
        return true;
    }
    if (m_bCareerSwitchPending)
    {
        // Do not prepare the route twice, but allow native PAD_ACCEPT ->
        // BUTTON_PRESSED processing to finish the permitted transition.
        return false;
    }
    if (!HasCompletedRacerPrologue())
    {
        RefreshLocalizedText();
        m_bPrologueWarningOpen = g_pGame->pFrontend->pDialog->ShowOk(action.szPackageName, m_szPrologueWarning);
        Log(
            m_bPrologueWarningOpen
                ? "Police Career blocked: prologue warning queued (native context dialog, OK)"
                : "Police Career blocked: prologue incomplete; warning dialog unavailable"
        );
        return true;
    }
    using TStockCareerReact = void(CPA_THISCALL*)(
        void* pOption,
        const char* szPackageName,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    const auto pStockCareerReact = RebasedFunction<TStockCareerReact>(game::address::function::UIMainCareerOptionReact);
    if (!g_pGame->pPlatform->pMemory->IsExecutableAddress(reinterpret_cast<const void*>(pStockCareerReact)))
    {
        m_bPoliceCareerIntent = false;
        Log("Police Career transition failed: stock Career handler unavailable");
        return true;
    }
    if (!SwitchToPoliceBranch())
    {
        m_bPoliceCareerIntent = false;
        m_bCareerSwitchPending = false;
        Log("Police Career transition failed: service car could not be selected");
        return true;
    }
    if (m_pFramework)
    {
        m_pFramework->RememberItemFocusForNextStartup(m_nItem);
    }
    // UIMain performs the real ExitComplete route after this handler sets
    // mode 0x001/0x100. Intent must already be visible when the native
    // MainMenu_Sub factory runs; a second manual screen switch creates the
    // observed Career -> Police double transition.
    m_bPoliceCareerIntent = true;
    m_bCareerSwitchPending = true;
    pStockCareerReact(
        action.pOption,
        action.szPackageName,
        game::feng_message::ButtonPressed,
        action.pObject,
        action.nParam1,
        action.nParam2
    );
    Log("Police Career selected through the MainMenu framework");
    return false;
}

void CPoliceCareerMenu::OnNotify(const nfs::CMainMenuFramework::SNotification& notification)
{
    RefreshLocalizedText();
    if (notification.nMessage == kDialogAccepted)
    {
        m_bPrologueWarningOpen = false;
    }
    const bool bAccept = notification.nMessage == game::feng_message::PadAccept || notification.nMessage ==
                         game::feng_message::ButtonPressed;
    if (notification.ePhase == nfs::CMainMenuFramework::ENotifyPhase::BeforeNative)
    {
        if ((bAccept && !notification.bThisItemSelected) || notification.nMessage == game::feng_message::PadBack)
        {
            SwitchToRacerBranch();
            m_bPoliceCareerIntent = false;
            m_bCareerSwitchPending = false;
        }
    }
}

bool CPoliceCareerMenu::OnActivateSubMenuItem(const nfs::CIconScrollerMenuFramework::SAction& action)
{
    m_bPoliceCareerIntent = true;
    if (!m_pProfile || !m_pProfile->IsInstalled())
    {
        Log("Police menu action blocked: native profile persistence is unavailable");
        return true;
    }

    const auto icon = g_pGame->pPlatform->pMemory->IsReadable(action.pOption, game::layout::IconOptionSize)
                          ? game::Field<std::uint32_t>(action.pOption, game::layout::IconOptionIconHash)
                          : 0u;
    if (icon == kContinueCareerIconHash)
    {
        if (!m_pProfile->EnsureActivePoliceProfile())
        {
            Log("Police Continue blocked: Police branch could not be initialized");
            return true;
        }
        if (!SwitchToPoliceBranch())
        {
            Log("Police Continue blocked: service car could not be selected");
            return true;
        }
        Log("Police Continue delegated to the stock resume event");
        return false;
    }
    if (icon == kLoadCareerIconHash)
    {
        if (!m_pProfile->EnsureActivePoliceProfile())
        {
            Log("Police Motor Pool blocked: Police branch could not be initialized");
            return true;
        }
        if (!SwitchToPoliceBranch())
        {
            Log("Police Motor Pool blocked: service car could not be selected");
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
    const auto policeState = bPoliceProfile ? m_pProfile->State() : CPoliceCareerProfile::SState{};
    const std::uint8_t nCurrentBin = policeState.ServiceBin();
    const auto* const pRank = g_pGame->pCareer->pProgression->RankForBin(nCurrentBin);
    if (bPoliceProfile && !pRank)
    {
        return;
    }
    std::size_t nRank = 0u;
    const auto& ranks = g_pGame->pCareer->pProgression->Ranks();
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
        const auto remaining = g_pGame->pCareer->pProgression->ExperienceToNextRank(policeState.nExperience);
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

    auto package = g_pGame->pFrontend->GetPackage(kMainMenuSubPackage);
    const bool bExperienceLabel = package.SetTextNode(kCareerLabelObjectHash, m_szExperienceLabel);
    const bool bRankLabel = package.SetLiteralTextNode(kBountyLabelObjectHash, m_szRankLabel);
    const bool bNextRankLabel = package.SetTextNode(kCashLabelObjectHash, m_szNextRankLabel);
    const bool bExperience = package.SetTextNode(kCareerDataObjectHash, szExperience);
    const bool bRank = package.SetTextNode(kBountyDataObjectHash, szRank);
    const bool bRemaining = package.SetTextNode(kCashDataObjectHash, szRemaining);
    if (!m_bSubMenuPresentationLogged && bExperienceLabel && bRankLabel && bNextRankLabel && bExperience && bRank &&
        bRemaining)
    {
        m_bSubMenuPresentationLogged = true;
        Log("Police menu title and profile statistics reached native FNG nodes");
    }
}

void CPoliceCareerMenu::OnNotifySubMenu(std::uint32_t nMessage)
{
    if (nMessage == game::feng_message::PadBack)
    {
        SwitchToRacerBranch();
        m_bPoliceCareerIntent = false;
        m_bCareerSwitchPending = false;
        m_bSubMenuPresentationLogged = false;
        Log("Police menu returned to MainMenu; Police Career intent cleared");
    }
}

bool CPoliceCareerMenu::OpenPoliceMotorPool()
{
    if (!EnterNativeCareerFrontendMode())
    {
        Log("Police Motor Pool blocked: native Career frontend mode unavailable");
        return true;
    }
    auto** const pManager = reinterpret_cast<void**>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::global::FEngManager
    ));
    using TSwitchScreen = void(CPA_THISCALL*)(
        void* pManager,
        const char* szPackageName,
        std::uint32_t nParam1,
        std::uint32_t nParam2,
        std::uint32_t nParam3
    );
    const auto pSwitchScreen = RebasedFunction<TSwitchScreen>(game::address::function::FEngSwitchScreen);
    if (!g_pGame->pPlatform->pMemory->IsReadable(pManager) || !*pManager || !g_pGame->pPlatform->pMemory->
        IsExecutableAddress(reinterpret_cast<const void*>(pSwitchScreen)))
    {
        Log("Police Motor Pool blocked: native screen switch unavailable");
        return true;
    }
    pSwitchScreen(*pManager, kCareerCarSelectPackage, 0u, 0u, 0u);
    Log("Police vehicle selection switched to stock Car_Select.fng");
    return true;
}

bool CPoliceCareerMenu::EnterNativeCareerFrontendMode()
{
    auto** const pDatabaseSlot = reinterpret_cast<std::uint8_t**>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::global::FrontendDatabase
    ));
    if (!g_pGame->pPlatform->pMemory->IsReadable(pDatabaseSlot, sizeof(*pDatabaseSlot)) || !g_pGame->pPlatform->pMemory
        ->IsReadable(*pDatabaseSlot, game::layout::FrontendDatabaseMainMenuMode + sizeof(std::uint32_t)))
    {
        return false;
    }

    auto& nMode = game::Field<std::uint32_t>(*pDatabaseSlot, game::layout::FrontendDatabaseMainMenuMode);
    const std::uint32_t nPreviousMode = nMode;
    // Use the stock main-menu Career car list. The branch switch has already
    // filtered owned records and restored the Police selection. Clear dealer
    // mode as well so this route cannot select the purchase catalog.
    nMode = (nMode & ~(game::frontend_mode::StockMask | game::frontend_mode::CarDealer)) |
            game::frontend_mode::MainMenuSubA;

    static constexpr std::size_t kLineCapacity = 128;
    char szLine[kLineCapacity]{};
    wsprintfA(szLine, "Police Motor Pool frontend mode normalized: %03X->%03X", nPreviousMode, nMode);
    Log(szLine);
    return true;
}

bool CPoliceCareerMenu::SwitchToPoliceBranch()
{
    if (!g_pGame->pCareer->pGarage->IsReady())
    {
        Log("Police Career blocked: garage/dealer adapters are unavailable");
        return false;
    }
    if (!m_pProfile || !m_pFrontendCareer || !m_pProfile->EnsureActivePoliceProfile())
    {
        return false;
    }
    const auto state = m_pProfile->State();
    const auto result = m_pFrontendCareer->IssueUnlockedPoliceFleet(
        state.ServiceBin(),
        state.nSelectedServiceCar,
        state.nSelectedRacerCar
    );
    if (result.profileUnavailable)
    {
        return false;
    }
    m_pProfile->SynchronizeSelectedCars(result.racerCar, result.serviceCar);
    return result.selectedCar != game::car_record::InvalidKey;
}

void CPoliceCareerMenu::SwitchToRacerBranch()
{
    if (!m_pFrontendCareer)
    {
        return;
    }
    const bool hasProfile = m_pProfile && m_pProfile->HasActivePoliceProfile();
    const auto state = hasProfile ? m_pProfile->State() : CPoliceCareerProfile::SState{};
    const auto result = m_pFrontendCareer->HidePoliceFleetFromCareer(
        state.nSelectedRacerCar,
        state.nSelectedServiceCar
    );
    if (!result.profileUnavailable && hasProfile)
    {
        m_pProfile->SynchronizeSelectedCars(result.racerCar, result.serviceCar);
    }
}

void CPoliceCareerMenu::RefreshLocalizedText()
{
    // Descriptors retain pointers to these member buffers. Refresh their
    // contents using the active language, never fixed Russian.bin bytes.
    struct SText
    {
        char* buffer;
        int capacity;
        const char* english;
        const wchar_t* russian;
    };
    const auto rank = m_pProfile && m_pProfile->HasActivePoliceProfile()
                          ? &g_pGame->pCareer->pProgression->RankForExperience(m_pProfile->State().nExperience)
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
        game::frontend_language::Russian || !g_pGame->pPlatform->pMemory->IsReadable(map, sizeof(*map)) || !g_pGame->
        pPlatform->pMemory->IsReadable(*map, game::layout::FrontendCharacterMapSize))
    {
        return;
    }

    // Native Unicode -> current language encoding, the inverse of the
    // conversion performed by FEngSetFormattedText. The wrapper is cdecl;
    // it delegates to the character-map thiscall method at 0x0056BE80.
    const auto code = reinterpret_cast<const std::uint8_t*>(g_pGame->pPlatform->pMemory->Rebase(kEncodeFrontendText));
    constexpr std::uint8_t signature[] = {
        0x8B,
        0x44,
        0x24,
        0x0C,
        0x8B,
        0x4C,
        0x24,
        0x08,
        0x8B,
        0x54,
        0x24,
        0x04,
        0x50,
        0x51
    };
    if (!g_pGame->pPlatform->pMemory->IsExecutableAddress(code) || !g_pGame->pPlatform->pMemory->IsReadable(
            code,
            sizeof(signature)
        ) || std::memcmp(code, signature, sizeof(signature)) != 0)
    {
        return;
    }
    using TEncode = bool(CPA_CDECL*)(char*, int, const wchar_t*);
    const auto encode = reinterpret_cast<TEncode>(g_pGame->pPlatform->pMemory->Rebase(kEncodeFrontendText));
    for (const auto& text : texts)
    {
        static constexpr std::size_t kEncodedCapacity = 256;
        char encoded[kEncodedCapacity]{};
        if (encode(encoded, text.capacity - game::frontend_language::TerminatorReserve, text.russian))
        {
            lstrcpynA(text.buffer, encoded, text.capacity);
        }
    }
}

void CPoliceCareerMenu::Log(const char* szMessage) const
{
    if (m_pLog && szMessage)
    {
        m_pLog(szMessage);
    }
}
} // namespace cpa::career
