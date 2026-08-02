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
constexpr char kStockMotorPoolPackage[] = "Car_Select.fng";
constexpr char kPoliceMotorPoolPackage[] = "Police_Car_Select.fng";
constexpr std::size_t kFactoryRecordSize = 8u;
constexpr std::size_t kFactoryNameOffset = 0u;
constexpr std::size_t kFactoryFunctionOffset = 4u;
// Direct frontend text uses Russian.bin's game-specific character map.
constexpr char kPoliceCareerLabel[] =
    "\x9A\x81\x8A\x83\xB0\x83\x96"; // "Полиция"
constexpr char kPoliceMenuTitle[] =
    "\x8D\x82\x86\xAC \x8C\x81\x8A\x83\xB0\x83\x83";
    // "меню полиции"
constexpr char kContinuePoliceLabel[] =
    "\x9A\x87\x81\x8E\x81\x8A\x98\x83\x85\x91";
    // "Продолжить"
constexpr char kMotorPoolLabel[] =
    "\xA6\x89\x85\x81\x8C\x84\x87\x8B";
    // "Автопарк"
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

// Recovered from the stock CCarSelect refresh routine (0x007ADA50) and
// Car_Select.fng's ObjD hierarchy. The heat meter and impound state are
// independent root groups, so Police can suppress the racer-only widgets
// without touching the three performance bars above them.
constexpr std::uint32_t kHeatMeterObjectHash = 0xF2492598u;
constexpr std::uint32_t kImpoundStateObjectHash = 0x75721326u;
constexpr std::uint32_t kSellControlsObjectHash = 0xD42F677Bu;
constexpr std::uint32_t kSellButtonObjectHash = 0xD6463100u;
constexpr std::uint32_t kSellLabelObjectHash = 0x03C8F64Fu;
constexpr std::uint32_t kMotorPoolPrimaryLabelHash = 0x19398802u;
constexpr std::uint32_t kMotorPoolPrimaryValueHash = 0x1930B057u;
constexpr std::uint32_t kMotorPoolSecondaryLabelHash = 0x20D113DCu;
constexpr std::uint32_t kMotorPoolSecondaryValueHash = 0x20C83C31u;

// These labels use Russian.bin's byte map but are assigned directly to the
// Police variant, so ordinary Career remains untouched.
constexpr char kCaseLabel[] =
    "\x8E\x82\x8A\x81:"; // "дело:"
constexpr char kRankLabel[] =
    "\x87\x84\x86\x93:"; // "ранг:"
constexpr char kVehicleLabel[] =
    "\x84\x89\x85\x81:"; // "авто:"
constexpr char kArrestsLabel[] =
    "\xA6\x87\x82\x88\x85\x90:"; // "Аресты:"
constexpr char kServicePointsLabel[] =
    "\x9E\x97\x8B\x83:"; // "Очки:"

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
    CPoliceCareerProfile& profile,
    CFrontendCareer& frontendCareer,
    TLog pLog)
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
        m_pProfile = nullptr;
        m_pFrontendCareer = nullptr;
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
            nullptr,
            nullptr,
            nullptr,
            true,
        },
        {
            "load_police_career",
            kLoadCareerIconHash,
            0u,
            0u,
            0u,
            kMotorPoolLabel,
            this,
            &ActivateSubMenuItem,
        },
        {
            "save_police_career",
            kSaveCareerIconHash,
            0u,
            0u,
            0u,
            nullptr,
            this,
            nullptr,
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
        m_pProfile = nullptr;
        m_pFrontendCareer = nullptr;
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

void CPoliceCareerMenu::OnMainMenuPackageStartup()
{
    RestoreMotorPoolFactoryAlias();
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
    m_bMotorPoolPresentationLogged = false;
    Log("Police menu return finalized at MainMenu package startup");
}

void CPoliceCareerMenu::OnMotorPoolRefresh()
{
    if (!HasActivePoliceCareer())
    {
        return;
    }

    CFEngPackage package(kPoliceMotorPoolPackage);
    if (!package.IsLoaded())
    {
        return;
    }
    // The native FEPackage constructor has already hashed the Police package
    // name and retained the stock Car Select factory record. Restore the
    // registry immediately so ordinary Car_Select.fng remains fully stock.
    RestoreMotorPoolFactoryAlias();

    const auto state = m_pProfile->State();
    char szArrests[24]{};
    char szServicePoints[24]{};
    wsprintfA(
        szArrests, "%lu",
        static_cast<unsigned long>(
            state.nTotalArrests));
    wsprintfA(
        szServicePoints, "%lu",
        static_cast<unsigned long>(
            state.nServicePoints));

    const bool bHeatHidden = package.SetObjectVisible(
        kHeatMeterObjectHash, false);
    const bool bImpoundHidden = package.SetObjectVisible(
        kImpoundStateObjectHash, false);
    const bool bSellControlsHidden = package.SetObjectVisible(
        kSellControlsObjectHash, false);
    const bool bSellButtonHidden = package.SetObjectVisible(
        kSellButtonObjectHash, false);
    const bool bSellLabelHidden = package.SetObjectVisible(
        kSellLabelObjectHash, false);
    const bool bArrestsLabel = package.SetLiteralTextNode(
        kMotorPoolPrimaryLabelHash, kArrestsLabel);
    const bool bArrestsValue = package.SetLiteralTextNode(
        kMotorPoolPrimaryValueHash, szArrests);
    const bool bPointsLabel = package.SetLiteralTextNode(
        kMotorPoolSecondaryLabelHash, kServicePointsLabel);
    const bool bPointsValue = package.SetLiteralTextNode(
        kMotorPoolSecondaryValueHash, szServicePoints);
    if (!m_bMotorPoolPresentationLogged &&
        bHeatHidden && bImpoundHidden &&
        bSellControlsHidden && bSellButtonHidden &&
        bSellLabelHidden &&
        bArrestsLabel && bArrestsValue &&
        bPointsLabel && bPointsValue)
    {
        m_bMotorPoolPresentationLogged = true;
        Log("Police Motor Pool racer widgets replaced by service statistics");
    }
}

bool CPoliceCareerMenu::PrepareMotorPoolResourceRegistration()
{
    return PrepareMotorPoolFactoryAlias();
}

void CPoliceCareerMenu::OnMotorPoolResourceReady()
{
    RestoreMotorPoolFactoryAlias();
    Log("Police_Car_Select.fng retained the native Car Select controller");
}

void CPoliceCareerMenu::RefreshActiveProfile()
{
    if (m_pProfile) m_pProfile->RefreshFromActiveUserProfile();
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
    if (!SwitchToPoliceBranch())
    {
        m_bPoliceCareerIntent = false;
        m_bCareerSwitchPending = false;
        Log("Police Career transition failed: service car could not be selected");
        return true;
    }
    if (m_pFramework)
    {
        m_pFramework->RememberItemFocusForNextStartup(
            m_nItem);
    }
    // UIMain performs the real ExitComplete route after this handler sets
    // mode 0x001/0x100. Intent must already be visible when the native
    // MainMenu_Sub factory runs; a second manual screen switch creates the
    // observed Career -> Police double transition.
    m_bPoliceCareerIntent = true;
    m_bCareerSwitchPending = true;
    pStockCareerReact(
        action.pOption, action.szPackageName,
        game::feng_message::ButtonPressed,
        action.pObject, action.nParam1, action.nParam2);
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
            SwitchToRacerBranch();
            m_bPoliceCareerIntent = false;
            m_bCareerSwitchPending = false;
        }
        return;
    }
}

bool CPoliceCareerMenu::OnActivateSubMenuItem(
    const CIconScrollerMenuFramework::SAction& action)
{
    m_bPoliceCareerIntent = true;
    if (!m_pProfile || !m_pProfile->IsInstalled())
    {
        Log("Police menu action blocked: native profile persistence is unavailable");
        return true;
    }

    if (action.nItem == 0u)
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
    if (action.nItem == 1u)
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

void CPoliceCareerMenu::OnPresentSubMenu(
    const CIconScrollerMenuFramework::SPresentation& presentation)
{
    RestoreMotorPoolFactoryAlias();
    if (!presentation.szPackageName ||
        lstrcmpiA(
            presentation.szPackageName,
            kMainMenuSubPackage) != 0)
    {
        return;
    }
    m_bCareerSwitchPending = false;
    if (m_pProfile)
    {
        m_pProfile->RefreshFromActiveUserProfile();
    }
    const bool bPoliceProfile =
        m_pProfile && m_pProfile->HasActivePoliceProfile();
    const auto policeState = bPoliceProfile
        ? m_pProfile->State()
        : CPoliceCareerProfile::SState{};
    const std::uint8_t nCurrentBin =
        policeState.nCurrentBin;
    const auto* const pRank =
        PoliceCareerProgression::RankForBin(nCurrentBin);
    if (bPoliceProfile && !pRank)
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
    if (bPoliceProfile)
    {
        wsprintfA(
            szCases, "%u/15",
            static_cast<unsigned>(
                PoliceCareerProgression::ClosedCaseCount(
                    nCurrentBin)));
        wsprintfA(
            szRank, "%u/5",
            static_cast<unsigned>(nRank));
        wsprintfA(
            szVehicles, "%u/4",
            static_cast<unsigned>(
                PoliceFleetProgression::UnlockedVehicleCount(
                    nCurrentBin)));
    }
    else
    {
        lstrcpynA(szCases, "--", sizeof(szCases));
        lstrcpynA(szRank, "--", sizeof(szRank));
        lstrcpynA(szVehicles, "--", sizeof(szVehicles));
    }

    CFEngPackage package(kMainMenuSubPackage);
    const bool bCaseLabel = package.SetTextNode(
        kCareerLabelObjectHash, kCaseLabel);
    const bool bRankLabel = package.SetTextNode(
        kBountyLabelObjectHash, kRankLabel);
    const bool bVehicleLabel = package.SetTextNode(
        kCashLabelObjectHash, kVehicleLabel);
    const bool bCases = package.SetTextNode(
        kCareerDataObjectHash, szCases);
    const bool bRank = package.SetTextNode(
        kBountyDataObjectHash, szRank);
    const bool bVehicles = package.SetTextNode(
        kCashDataObjectHash, szVehicles);
    if (!m_bSubMenuPresentationLogged &&
        bCaseLabel && bRankLabel && bVehicleLabel &&
        bCases && bRank && bVehicles)
    {
        m_bSubMenuPresentationLogged = true;
        Log("Police menu title and profile statistics reached native FNG nodes");
    }
}

bool CPoliceCareerMenu::PrepareMotorPoolFactoryAlias()
{
    if (m_pMotorPoolFactoryRecord)
    {
        return true;
    }
    auto* const pBegin = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(
            game::address::global::FEngScreenFactoryTableBegin));
    auto* const pEnd = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(
            game::address::global::FEngScreenFactoryTableEnd));
    if (!GameMemory::IsReadable(
            pBegin, static_cast<std::size_t>(pEnd - pBegin)))
    {
        return false;
    }
    for (auto* pRecord = pBegin;
         pRecord < pEnd; pRecord += kFactoryRecordSize)
    {
        const auto* const szName =
            *reinterpret_cast<const char* const*>(
                pRecord + kFactoryNameOffset);
        if (!GameMemory::IsReadable(
                szName, sizeof(kStockMotorPoolPackage)) ||
            lstrcmpiA(szName, kStockMotorPoolPackage) != 0)
        {
            continue;
        }
        const auto pFactory =
            *reinterpret_cast<void* const*>(
                pRecord + kFactoryFunctionOffset);
        if (!GameMemory::IsExecutableAddress(pFactory))
        {
            return false;
        }
        DWORD nOldProtection = 0u;
        if (!VirtualProtect(
                pRecord + kFactoryNameOffset,
                sizeof(const char*), PAGE_READWRITE,
                &nOldProtection))
        {
            return false;
        }
        m_pMotorPoolFactoryRecord = pRecord;
        m_szStockMotorPoolFactoryName = szName;
        *reinterpret_cast<const char**>(
            pRecord + kFactoryNameOffset) =
                kPoliceMotorPoolPackage;
        DWORD nIgnored = 0u;
        VirtualProtect(
            pRecord + kFactoryNameOffset,
            sizeof(const char*), nOldProtection,
            &nIgnored);
        FlushInstructionCache(
            GetCurrentProcess(),
            pRecord + kFactoryNameOffset,
            sizeof(const char*));
        return true;
    }
    return false;
}

void CPoliceCareerMenu::RestoreMotorPoolFactoryAlias()
{
    if (!m_pMotorPoolFactoryRecord ||
        !m_szStockMotorPoolFactoryName)
    {
        return;
    }
    auto* const pRecord = static_cast<std::uint8_t*>(
        m_pMotorPoolFactoryRecord);
    DWORD nOldProtection = 0u;
    if (VirtualProtect(
            pRecord + kFactoryNameOffset,
            sizeof(const char*), PAGE_READWRITE,
            &nOldProtection))
    {
        *reinterpret_cast<const char**>(
            pRecord + kFactoryNameOffset) =
                m_szStockMotorPoolFactoryName;
        DWORD nIgnored = 0u;
        VirtualProtect(
            pRecord + kFactoryNameOffset,
            sizeof(const char*), nOldProtection,
            &nIgnored);
        FlushInstructionCache(
            GetCurrentProcess(),
            pRecord + kFactoryNameOffset,
            sizeof(const char*));
    }
    m_pMotorPoolFactoryRecord = nullptr;
    m_szStockMotorPoolFactoryName = nullptr;
}

bool CPoliceCareerMenu::OpenPoliceMotorPool()
{
    if (!PrepareMotorPoolFactoryAlias())
    {
        Log("Police Motor Pool blocked: Car Select factory alias unavailable");
        return true;
    }
    auto** const pManager = reinterpret_cast<void**>(
        GameMemory::Rebase(
            game::address::global::FEngManager));
    using TSwitchScreen = void(CPA_THISCALL*)(
        void* pManager, const char* szPackageName,
        std::uint32_t nParam1, std::uint32_t nParam2,
        std::uint32_t nParam3);
    const auto pSwitchScreen = RebasedFunction<TSwitchScreen>(
        game::address::function::FEngSwitchScreen);
    if (!GameMemory::IsReadable(pManager) || !*pManager ||
        !GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(pSwitchScreen)))
    {
        RestoreMotorPoolFactoryAlias();
        Log("Police Motor Pool blocked: native screen switch unavailable");
        return true;
    }
    pSwitchScreen(
        *pManager, kPoliceMotorPoolPackage,
        0u, 0u, 0u);
    Log("Police Motor Pool switched to Police_Car_Select.fng");
    return true;
}

void CPoliceCareerMenu::OnNotifySubMenu(
    std::uint32_t nMessage)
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

bool CPoliceCareerMenu::SwitchToPoliceBranch()
{
    if (!m_pProfile || !m_pFrontendCareer ||
        !m_pProfile->EnsureActivePoliceProfile())
    {
        return false;
    }
    const auto state = m_pProfile->State();
    const auto result = m_pFrontendCareer->IssueUnlockedPoliceFleet(
        state.nCurrentBin,
        state.nSelectedServiceCar,
        state.nSelectedRacerCar);
    if (result.profileUnavailable)
    {
        return false;
    }
    m_pProfile->SynchronizeNativeProgress(result.currentBin);
    m_pProfile->SynchronizeSelectedCars(
        result.racerCar, result.serviceCar);
    return result.selectedCar != 0xFFFFFFFFu;
}

void CPoliceCareerMenu::SwitchToRacerBranch()
{
    RestoreMotorPoolFactoryAlias();
    m_bMotorPoolPresentationLogged = false;
    if (!m_pFrontendCareer)
    {
        return;
    }
    const bool hasProfile =
        m_pProfile && m_pProfile->HasActivePoliceProfile();
    const auto state = hasProfile
        ? m_pProfile->State()
        : CPoliceCareerProfile::SState{};
    const auto result = m_pFrontendCareer->HidePoliceFleetFromCareer(
        state.nSelectedRacerCar,
        state.nSelectedServiceCar);
    if (!result.profileUnavailable && hasProfile)
    {
        m_pProfile->SynchronizeSelectedCars(
            result.racerCar, result.serviceCar);
    }
}

void CPoliceCareerMenu::Log(const char* szMessage) const
{
    if (m_pLog && szMessage)
    {
        m_pLog(szMessage);
    }
}

} // namespace cpa::nfs
