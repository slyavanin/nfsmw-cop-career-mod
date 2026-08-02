#include "nfs/police_career_menu.hpp"

#include <windows.h>

#include <cstdint>

#include "campaign/police_career.hpp"
#include "campaign/police_fleet.hpp"
#include "core/game_memory.hpp"
#include "nfs/feng_package.hpp"
#include "nfs/game_memory.hpp"

namespace cpa::nfs
{
namespace
{

constexpr char kMainMenuSubPackage[] = "MainMenu_Sub.fng";
// Direct frontend text uses Russian.bin's game-specific character map.
constexpr char kPoliceCareerLabel[] =
    "\x9A\x81\x8A\x83\xB0\x83\x96"; // "Полиция"
constexpr char kPoliceMenuTitle[] =
    "\x8D\x82\x86\xAC \x8C\x81\x8A\x83\xB0\x83\x83";
    // "меню полиции"
constexpr char kContinuePoliceLabel[] =
    "\x9A\x87\x81\x8E\x81\x8A\x98\x83\x85\x91 "
    "\x88\x8A\x8F\x98\x95\x8F";
    // "Продолжить службу"
constexpr char kNewPoliceLabel[] =
    "\x9D\x81\x89\x84\x96 "
    "\x88\x8A\x8F\x98\x95\x84";
    // "Новая служба"
constexpr char kLoadPoliceLabel[] =
    "\xB7\x84\x93\x87\x8F\x92\x83\x85\x91 "
    "\x88\x8A\x8F\x98\x95\x8F";
    // "Загрузить службу"
constexpr std::uint32_t kPoliceCareerIconHash = 0x508D9F58u;
constexpr std::uint32_t kCareerLanguageHash = 0x5815A2B5u;
constexpr std::uint32_t kStockCareerIconHash = 0x03704F3Du;

constexpr std::uint32_t kContinueCareerIconHash = 0x12BB5EA2u;
constexpr std::uint32_t kNewCareerIconHash = 0x2C14AC23u;
constexpr std::uint32_t kLoadCareerIconHash = 0xC6A1A6E0u;
constexpr std::uint32_t kContinueLanguageHash = 0x8098A54Cu;
constexpr std::uint32_t kTitleObjectHash1 = 0x03C458C1u;
constexpr std::uint32_t kTitleObjectHash2 = 0xB5C74226u;
constexpr std::uint32_t kCareerDataObjectHash = 0x403063CAu;
constexpr std::uint32_t kBountyDataObjectHash = 0x322B18F9u;
constexpr std::uint32_t kCashDataObjectHash = 0x1930B057u;

// These prefixes are copied from the installed Russian.bin character map.
// The values are written as direct FEng strings so the stock language file is
// not modified globally for an ordinary Career screen.
constexpr char kCasesPrefix[] =
    "\xAD\xA5\xB1\x9E"; // stock RAP_CASE_FILE prefix
constexpr char kRankPrefix[] =
    "\xA3\x82\x8B\x8F\xB3\x83\x94 \x87\x84\x86\x93";
    // stock ON_RANK_CurrentRank text
constexpr char kVehiclesPrefix[] =
    "\xA6\x9F\xA3\x9E\xB2\x9E\xB6\xA2\xB1\xC1";
    // stock EG_CAR "CURRENT VEHICLE" prefix

template <typename TFunction>
TFunction RebasedFunction(std::uintptr_t nPreferredAddress)
{
    return reinterpret_cast<TFunction>(
        GameMemory::Rebase(nPreferredAddress));
}

} // namespace

bool CPoliceCareerMenu::Register(
    CMainMenuFramework& framework,
    CIconScrollerMenuFramework& subMenuFramework,
    TLog pLog)
{
    if (IsRegistered())
    {
        return m_pFramework == &framework;
    }
    m_pFramework = &framework;
    m_pSubMenuFramework = &subMenuFramework;
    m_pLog = pLog;
    CMainMenuFramework::SItemDescriptor descriptor{};
    descriptor.szId = "police_career";
    descriptor.nIconHash = kPoliceCareerIconHash;
    descriptor.nLanguageHash = kCareerLanguageHash;
    descriptor.nInsertAfterIconHash = kStockCareerIconHash;
    descriptor.szSelectedLabel = kPoliceCareerLabel;
    descriptor.pContext = this;
    descriptor.pActivate = &Activate;
    descriptor.pNotify = &Notify;
    if (!framework.RegisterItem(descriptor, &m_nItem))
    {
        m_pFramework = nullptr;
        m_pSubMenuFramework = nullptr;
        m_nItem = CMainMenuFramework::InvalidItem;
        Log("Police Career could not register its MainMenu item");
        return false;
    }

    const CIconScrollerMenuFramework::SItemDescriptor subItems[] = {
        {
            "continue_police_career",
            kContinueCareerIconHash,
            0u,
            kContinueLanguageHash,
            0u,
            kContinuePoliceLabel,
            this,
            &ActivateSubMenuItem,
        },
        {
            "new_police_career",
            kNewCareerIconHash,
            0u,
            0u,
            0u,
            kNewPoliceLabel,
            this,
            &ActivateSubMenuItem,
        },
        {
            "load_police_career",
            kLoadCareerIconHash,
            0u,
            0u,
            0u,
            kLoadPoliceLabel,
            this,
            &ActivateSubMenuItem,
        },
    };
    CIconScrollerMenuFramework::SMenuDescriptor subMenu{};
    subMenu.szId = "police_career_submenu";
    subMenu.szPackageName = kMainMenuSubPackage;
    subMenu.pContext = this;
    subMenu.pIsActive = &IsPoliceSubMenuActive;
    subMenu.pPresent = &PresentSubMenu;
    subMenu.pNotify = &NotifySubMenu;
    subMenu.szTitle = kPoliceMenuTitle;
    subMenu.nTitleObjectHash1 = kTitleObjectHash1;
    subMenu.nTitleObjectHash2 = kTitleObjectHash2;
    subMenu.pItems = subItems;
    subMenu.nItemCount =
        static_cast<std::uint32_t>(
            sizeof(subItems) / sizeof(subItems[0]));
    if (!subMenuFramework.RegisterMenu(subMenu))
    {
        m_pFramework = nullptr;
        m_pSubMenuFramework = nullptr;
        Log("Police Career could not register its MainMenu_Sub variant");
        return false;
    }
    Log("Police Career registered with the MainMenu framework");
    return true;
}

bool CPoliceCareerMenu::IsPoliceSubMenuActive(
    void* pContext)
{
    return pContext &&
        static_cast<CPoliceCareerMenu*>(pContext)->
            m_bPoliceCareerIntent;
}

bool CPoliceCareerMenu::ActivateSubMenuItem(
    void* pContext,
    const CIconScrollerMenuFramework::SAction& action)
{
    return pContext
        ? static_cast<CPoliceCareerMenu*>(pContext)->
              OnActivateSubMenuItem(action)
        : false;
}

void CPoliceCareerMenu::PresentSubMenu(
    void* pContext,
    const CIconScrollerMenuFramework::SPresentation& presentation)
{
    if (pContext)
    {
        static_cast<CPoliceCareerMenu*>(pContext)->
            OnPresentSubMenu(presentation);
    }
}

void CPoliceCareerMenu::NotifySubMenu(
    void* pContext, std::uint32_t nMessage,
    void*, std::uint32_t, std::uint32_t)
{
    if (pContext)
    {
        static_cast<CPoliceCareerMenu*>(pContext)->
            OnNotifySubMenu(nMessage);
    }
}

void CPoliceCareerMenu::OnIconResourceReady()
{
    if (m_pFramework)
    {
        m_pFramework->OnTextureResourceReady(
            kPoliceCareerIconHash);
    }
}

bool CPoliceCareerMenu::Activate(
    void* pContext,
    const CMainMenuFramework::SAction& action)
{
    return pContext
        ? static_cast<CPoliceCareerMenu*>(pContext)->
              OnActivate(action)
        : false;
}

void CPoliceCareerMenu::Notify(
    void* pContext,
    const CMainMenuFramework::SNotification& notification)
{
    if (pContext)
    {
        static_cast<CPoliceCareerMenu*>(pContext)->
            OnNotify(notification);
    }
}

bool CPoliceCareerMenu::OnActivate(
    const CMainMenuFramework::SAction& action)
{
    // PAD_ACCEPT and the resulting option BUTTON_PRESSED can both reach the
    // framework. One pending route is enough; this keeps activation idempotent.
    if (m_bCareerSwitchPending)
    {
        return true;
    }
    using TStockCareerReact = void(CPA_THISCALL*)(
        void* pOption, const char* szPackageName,
        std::uint32_t nMessage, void* pObject,
        std::uint32_t nParam1, std::uint32_t nParam2);
    const auto pStockCareerReact =
        RebasedFunction<TStockCareerReact>(
            game::address::function::UIMainCareerOptionReact);
    if (!GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(pStockCareerReact)))
    {
        m_bPoliceCareerIntent = false;
        Log("Police Career transition failed: stock Career handler unavailable");
        return false;
    }
    pStockCareerReact(
        action.pOption, action.szPackageName,
        game::feng_message::ButtonPressed,
        action.pObject, action.nParam1, action.nParam2);
    m_bPoliceCareerIntent = true;
    m_bCareerSwitchPending = true;
    Log("Police Career selected through the MainMenu framework");
    return true;
}

void CPoliceCareerMenu::OnNotify(
    const CMainMenuFramework::SNotification& notification)
{
    const bool bAccept =
        notification.nMessage == game::feng_message::PadAccept ||
        notification.nMessage == game::feng_message::ButtonPressed;
    if (notification.ePhase ==
            CMainMenuFramework::ENotifyPhase::BeforeNative)
    {
        if ((bAccept && !notification.bThisItemSelected) ||
            notification.nMessage == game::feng_message::PadBack)
        {
            m_bPoliceCareerIntent = false;
            m_bCareerSwitchPending = false;
        }
        return;
    }
    if (m_bCareerSwitchPending)
    {
        m_bCareerSwitchPending = false;
        SwitchToCareerSubMenu();
    }
}

bool CPoliceCareerMenu::OnActivateSubMenuItem(
    const CIconScrollerMenuFramework::SAction& action)
{
    // Intent is feature state, not a stolen cFrontendDatabase mode bit. Keep
    // it active while the exact stock Continue/New/Load React method performs
    // its save, profile or screen transition.
    m_bPoliceCareerIntent = true;
    char szLine[128]{};
    wsprintfA(
        szLine,
        "Police menu delegated item %u to its native Career action",
        static_cast<unsigned>(action.nItem));
    Log(szLine);
    return false;
}

void CPoliceCareerMenu::OnPresentSubMenu(
    const CIconScrollerMenuFramework::SPresentation& presentation)
{
    if (!presentation.szPackageName ||
        lstrcmpiA(
            presentation.szPackageName,
            kMainMenuSubPackage) != 0)
    {
        return;
    }
    auto** const ppFrontendDatabase =
        reinterpret_cast<std::uint8_t**>(
            GameMemory::Rebase(
                game::address::global::FrontendDatabase));
    if (!GameMemory::IsReadable(
            ppFrontendDatabase,
            sizeof(*ppFrontendDatabase)) ||
        !GameMemory::IsReadable(
            *ppFrontendDatabase,
            game::layout::FrontendDatabaseUserProfile +
                sizeof(void*)))
    {
        return;
    }
    auto* const pUserProfile = game::Field<std::uint8_t*>(
        *ppFrontendDatabase,
        game::layout::FrontendDatabaseUserProfile);
    if (!GameMemory::IsReadable(
            pUserProfile,
            game::layout::UserProfileCurrentBin +
                sizeof(std::uint8_t)))
    {
        return;
    }

    const std::uint8_t nCurrentBin =
        game::Field<const std::uint8_t>(
            pUserProfile,
            game::layout::UserProfileCurrentBin);
    const auto* const pRank =
        PoliceCareerProgression::RankForBin(nCurrentBin);
    if (!pRank)
    {
        return;
    }
    std::size_t nRank = 0u;
    const auto& ranks = PoliceCareerProgression::Ranks();
    for (std::size_t nIndex = 0u;
         nIndex < ranks.size(); ++nIndex)
    {
        if (&ranks[nIndex] == pRank)
        {
            nRank = nIndex + 1u;
            break;
        }
    }

    char szCases[64]{};
    char szRank[64]{};
    char szVehicles[64]{};
    wsprintfA(
        szCases, "%s: %u/15", kCasesPrefix,
        static_cast<unsigned>(
            PoliceCareerProgression::ClosedCaseCount(
                nCurrentBin)));
    wsprintfA(
        szRank, "%s: %u/5", kRankPrefix,
        static_cast<unsigned>(nRank));
    wsprintfA(
        szVehicles, "%s: %u/4", kVehiclesPrefix,
        static_cast<unsigned>(
            PoliceFleetProgression::UnlockedVehicleCount(
                nCurrentBin)));

    CFEngPackage package(kMainMenuSubPackage);
    const bool bCases = package.SetTextNode(
        kCareerDataObjectHash, szCases);
    const bool bRank = package.SetTextNode(
        kBountyDataObjectHash, szRank);
    const bool bVehicles = package.SetTextNode(
        kCashDataObjectHash, szVehicles);
    if (!m_bSubMenuPresentationLogged &&
        bCases && bRank && bVehicles)
    {
        m_bSubMenuPresentationLogged = true;
        Log("Police menu title and profile statistics reached native FNG nodes");
    }
}

void CPoliceCareerMenu::OnNotifySubMenu(
    std::uint32_t nMessage)
{
    if (nMessage == game::feng_message::PadBack)
    {
        m_bPoliceCareerIntent = false;
        m_bCareerSwitchPending = false;
        m_bSubMenuPresentationLogged = false;
        Log("Police menu returned to MainMenu; Police Career intent cleared");
    }
}

bool CPoliceCareerMenu::SwitchToCareerSubMenu()
{
    auto** const pManager = reinterpret_cast<void**>(
        GameMemory::Rebase(
            game::address::global::FEngManager));
    if (!GameMemory::IsReadable(pManager) || !*pManager)
    {
        Log("Police Career transition failed: FEng manager unavailable");
        return false;
    }
    using TSwitchScreen = void(CPA_THISCALL*)(
        void* pManager, const char* szPackageName,
        std::uint32_t nArgument1,
        std::uint32_t nArgument2, bool bInGame);
    const auto pSwitchScreen = RebasedFunction<TSwitchScreen>(
        game::address::function::FEngSwitchScreen);
    if (!GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(pSwitchScreen)))
    {
        Log("Police Career transition failed: screen switch unavailable");
        return false;
    }
    pSwitchScreen(
        *pManager, kMainMenuSubPackage,
        0u, 0u, false);
    Log("Police Career switched to the declarative Police submenu");
    return true;
}

void CPoliceCareerMenu::Log(const char* szMessage) const
{
    if (m_pLog && szMessage)
    {
        m_pLog(szMessage);
    }
}

} // namespace cpa::nfs
