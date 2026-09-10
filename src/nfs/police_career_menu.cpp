#include "nfs/police_career_menu.hpp"
#include "nfs/police_garage.hpp"

#include <windows.h>

#include <cstdint>
#include <cstring>

#include "campaign/police_career.hpp"
#include "campaign/police_fleet.hpp"
#include "core/game_memory.hpp"
#include "nfs/feng_package.hpp"
#include "nfs/frontend_dialog.hpp"
#include "nfs/game_memory.hpp"

namespace cpa::nfs
{
namespace
{

constexpr char kMainMenuSubPackage[] = "MainMenu_Sub.fng";
constexpr char kPoliceMotorPoolPackage[] = "Police_Car_Select.fng";
// The active language ID is read by 0x0057E6F0. The descriptor table at
// 0x008F40F8 assigns RUSSIAN ID 13. Never feed Russian bytes to English.bin.
constexpr std::uintptr_t kActiveLanguage = 0x008F41C0u;
constexpr std::uintptr_t kActiveCharacterMap = 0x0091CF84u;
constexpr std::uintptr_t kEncodeFrontendText = 0x0057E8A0u;
constexpr std::uint32_t kDialogAccepted = CFrontendDialog::DismissedMessage;

bool HasCompletedRacerPrologue()
{
    const auto slot = reinterpret_cast<std::uint8_t**>(
        GameMemory::Rebase(game::address::global::FrontendDatabase));
    if (!GameMemory::IsReadable(slot, sizeof(*slot)) ||
        !GameMemory::IsReadable(*slot,
            game::layout::FrontendDatabaseUserProfile + sizeof(void*)))
        return false;
    const auto profile = game::Field<std::uint8_t*>(
        *slot, game::layout::FrontendDatabaseUserProfile);
    if (!GameMemory::IsReadable(profile,
            game::layout::UserProfileCurrentBin + 1u) || !profile[0])
        return false;
    // Stock frontend distinguishes introductory bin 16 at 0x005326EA and
    // 0x00561393. Bins 15..1 are Blacklist progression; 0 is completion.
    return profile[game::layout::UserProfileCurrentBin] <= 15u;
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
constexpr std::uint32_t kMotorPoolCurrentCarHash = 0x6F25A248u;
constexpr std::uint32_t kMotorPoolTotalCarsHash = 0xB2037BDCu;
// Challenge-Series police presets intentionally reuse development metadata.
// Stock Car_Select consequently exposes its authored "Debug: 911 Turbo"
// group and an unrelated civilian manufacturer logo. Neither describes a
// service vehicle, so Police_Car_Select suppresses both complete groups.
constexpr std::uint32_t kDebugVehicleNameGroupHash = 0xE0CB0567u;
constexpr std::uint32_t kManufacturerGroupHash = 0xB270BCB0u;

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
            m_szContinueLabel,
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
            m_szMotorPoolLabel,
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
    subMenu.szTitle = m_szMenuTitle;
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
    m_bMotorPoolPresentationLogged = false;
    Log("Police menu return finalized at MainMenu package startup");
}

void CPoliceCareerMenu::OnMotorPoolRefresh(void* pCarSelect)
{
    RefreshLocalizedText();
    if (!HasActivePoliceCareer())
    {
        return;
    }

    CFEngPackage package(kPoliceMotorPoolPackage);
    if (!package.IsLoaded())
    {
        return;
    }
    unsigned nCurrentCar = 1u;
    unsigned nTotalCars = static_cast<unsigned>(
        PoliceFleetProgression::UnlockedVehicleCount(
            m_pProfile->State().nCurrentBin));
    if (GameMemory::IsReadable(pCarSelect, 0x38u))
    {
        auto* const pScreen = static_cast<std::uint8_t*>(pCarSelect);
        void* const pSentinel = pScreen + 0x2Cu;
        void* const pSelected =
            *reinterpret_cast<void**>(pScreen + 0x34u);
        void* pNode = *reinterpret_cast<void**>(pSentinel);
        nCurrentCar = 0u;
        nTotalCars = 0u;
        while (pNode && pNode != pSentinel && nTotalCars < 64u &&
               GameMemory::IsReadable(pNode, sizeof(void*)))
        {
            ++nTotalCars;
            if (!nCurrentCar && pNode == pSelected)
            {
                nCurrentCar = nTotalCars;
            }
            pNode = *reinterpret_cast<void**>(pNode);
        }
        if (!nCurrentCar && nTotalCars)
        {
            nCurrentCar = 1u;
        }
    }
    if (!nTotalCars)
    {
        nTotalCars = 1u;
    }
    char szCurrentCar[12]{};
    char szTotalCars[12]{};
    wsprintfA(szCurrentCar, "%u", nCurrentCar);
    wsprintfA(szTotalCars, "%u", nTotalCars);
    const bool bCurrentCar = package.SetLiteralTextNode(
        kMotorPoolCurrentCarHash, szCurrentCar);
    const bool bTotalCars = package.SetLiteralTextNode(
        kMotorPoolTotalCarsHash, szTotalCars);
    const bool bDebugNameHidden = package.SetObjectVisible(
        kDebugVehicleNameGroupHash, false);
    const bool bManufacturerHidden = package.SetObjectVisible(
        kManufacturerGroupHash, false);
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
        kMotorPoolPrimaryLabelHash, m_szArrestsLabel);
    const bool bArrestsValue = package.SetLiteralTextNode(
        kMotorPoolPrimaryValueHash, szArrests);
    const bool bPointsLabel = package.SetLiteralTextNode(
        kMotorPoolSecondaryLabelHash, m_szServicePointsLabel);
    const bool bPointsValue = package.SetLiteralTextNode(
        kMotorPoolSecondaryValueHash, szServicePoints);
    if (!m_bMotorPoolPresentationLogged &&
        bHeatHidden && bImpoundHidden &&
        bSellControlsHidden && bSellButtonHidden &&
        bSellLabelHidden && bCurrentCar && bTotalCars &&
        bDebugNameHidden && bManufacturerHidden &&
        bArrestsLabel && bArrestsValue &&
        bPointsLabel && bPointsValue)
    {
        m_bMotorPoolPresentationLogged = true;
        Log("Police Motor Pool racer widgets replaced by service statistics");
    }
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
        m_bPrologueWarningOpen = CFrontendDialog::ShowOk(
            action.szPackageName, m_szPrologueWarning);
        Log(m_bPrologueWarningOpen
            ? "Police Career blocked: prologue warning queued (native context dialog, OK)"
            : "Police Career blocked: prologue incomplete; warning dialog unavailable");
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
    return false;
}

void CPoliceCareerMenu::OnNotify(
    const CMainMenuFramework::SNotification& notification)
{
    RefreshLocalizedText();
    if (notification.nMessage == kDialogAccepted)
        m_bPrologueWarningOpen = false;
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

void CPoliceCareerMenu::RefreshLocalizedText()
{
    // Descriptors retain pointers to these member buffers. Refresh their
    // contents using the active language, never fixed Russian.bin bytes.
    struct SText { char* buffer; int capacity; const char* english; const wchar_t* russian; };
    const SText texts[] = {
        {m_szEntryLabel, sizeof(m_szEntryLabel), "Police", L"Полиция"},
        {m_szPrologueWarning, sizeof(m_szPrologueWarning), "Complete the main Career prologue in the current profile first.", L"Сначала пройдите пролог основной карьеры в текущем профиле."},
        {m_szMenuTitle, sizeof(m_szMenuTitle), "Police menu", L"Меню полиции"},
        {m_szContinueLabel, sizeof(m_szContinueLabel), "Continue", L"Продолжить"},
        {m_szMotorPoolLabel, sizeof(m_szMotorPoolLabel), "Motor Pool", L"Автопарк"},
        {m_szCaseLabel, sizeof(m_szCaseLabel), "Cases:", L"Дела:"},
        {m_szRankLabel, sizeof(m_szRankLabel), "Rank:", L"Ранг:"},
        {m_szVehicleLabel, sizeof(m_szVehicleLabel), "Vehicles:", L"Авто:"},
        {m_szArrestsLabel, sizeof(m_szArrestsLabel), "Arrests:", L"Аресты:"},
        {m_szServicePointsLabel, sizeof(m_szServicePointsLabel), "Points:", L"Очки:"},
    };
    for (const auto& text : texts)
        lstrcpynA(text.buffer, text.english, text.capacity);
    const auto language = reinterpret_cast<const std::uint32_t*>(
        GameMemory::Rebase(kActiveLanguage));
    const auto map = reinterpret_cast<const void* const*>(
        GameMemory::Rebase(kActiveCharacterMap));
    if (!GameMemory::IsReadable(language, sizeof(*language)) ||
        *language != 13u || !GameMemory::IsReadable(map, sizeof(*map)) ||
        !GameMemory::IsReadable(*map, 0x204u))
        return;

    // Native Unicode -> current language encoding, the inverse of the
    // conversion performed by FEngSetFormattedText. The wrapper is cdecl;
    // it delegates to the character-map thiscall method at 0x0056BE80.
    const auto code = reinterpret_cast<const std::uint8_t*>(
        GameMemory::Rebase(kEncodeFrontendText));
    constexpr std::uint8_t signature[] = {
        0x8B, 0x44, 0x24, 0x0C, 0x8B, 0x4C, 0x24, 0x08,
        0x8B, 0x54, 0x24, 0x04, 0x50, 0x51};
    if (!GameMemory::IsExecutableAddress(code) ||
        !GameMemory::IsReadable(code, sizeof(signature)) ||
        std::memcmp(code, signature, sizeof(signature)) != 0)
        return;
    using TEncode = bool(CPA_CDECL*)(char*, int, const wchar_t*);
    const auto encode = reinterpret_cast<TEncode>(
        GameMemory::Rebase(kEncodeFrontendText));
    for (const auto& text : texts)
    {
        char encoded[256]{};
        if (encode(encoded, text.capacity - 2, text.russian))
            lstrcpynA(text.buffer, encoded, text.capacity);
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
    if (!presentation.szPackageName ||
        lstrcmpiA(
            presentation.szPackageName,
            kMainMenuSubPackage) != 0)
    {
        return;
    }
    RefreshLocalizedText();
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
        kCareerLabelObjectHash, m_szCaseLabel);
    const bool bRankLabel = package.SetTextNode(
        kBountyLabelObjectHash, m_szRankLabel);
    const bool bVehicleLabel = package.SetTextNode(
        kCashLabelObjectHash, m_szVehicleLabel);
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

bool CPoliceCareerMenu::OpenPoliceMotorPool()
{
    if (!EnterNativeCareerFrontendMode())
    {
        Log("Police Motor Pool blocked: native Career frontend mode unavailable");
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
        Log("Police Motor Pool blocked: native screen switch unavailable");
        return true;
    }
    pSwitchScreen(
        *pManager, kPoliceMotorPoolPackage,
        0u, 0u, 0u);
    Log("Police Motor Pool switched to Police_Car_Select.fng");
    return true;
}

bool CPoliceCareerMenu::EnterNativeCareerFrontendMode()
{
    auto** const pDatabaseSlot = reinterpret_cast<std::uint8_t**>(
        GameMemory::Rebase(
            game::address::global::FrontendDatabase));
    if (!GameMemory::IsReadable(
            pDatabaseSlot, sizeof(*pDatabaseSlot)) ||
        !GameMemory::IsReadable(
            *pDatabaseSlot,
            game::layout::FrontendDatabaseMainMenuMode +
                sizeof(std::uint32_t)))
    {
        return false;
    }

    auto& nMode = game::Field<std::uint32_t>(
        *pDatabaseSlot,
        game::layout::FrontendDatabaseMainMenuMode);
    const std::uint32_t nPreviousMode = nMode;
    // CCarSelect branches on bit 0 throughout 0x007C2780 and 0x007ADA50.
    // A direct custom-screen transition can retain My Cars/online/profile
    // bits, which makes the stock controller expose all presets. Preserve
    // the native MainMenu_Sub car-list branch here.  GarageMain independently
    // checks bit 8 at 0x007A1E70: with it set, the native camera mover loads
    // angle_entry/final_career_manager instead of angle_entry/final_main_fe.
    // This is the stock Career showroom framing and keeps all interpolation
    // inside SelectCarCameraMover.  Bit 15 must remain clear: 0x8001 switches
    // CCarSelect to the loaded Career/dealer source instead of the isolated
    // FEPlayerCar list prepared for Police.
    nMode = (nMode & ~game::frontend_mode::StockMask) |
        game::frontend_mode::MainMenuSubA |
        game::frontend_mode::CareerManagerCamera;

    char szLine[128]{};
    wsprintfA(
        szLine,
        "Police Motor Pool frontend mode normalized: %03X->%03X",
        nPreviousMode,
        nMode);
    Log(szLine);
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
    if (!CPoliceGarage::IsReady())
    {
        Log("Police Career blocked: garage/dealer adapters are unavailable");
        return false;
    }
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
