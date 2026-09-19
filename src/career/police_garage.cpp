#include "career/police_garage.hpp"
#include "game/game.hpp"

#include <cstddef>
#include "nfs/mw05/executable_profile.hpp"
#include "career/constants/career_constants.hpp"
#include "nfs/mw05/constants.hpp"
#include "nfs/mw05/layouts.hpp"
#include "nfs/mw05/addresses.hpp"
#include "core/x86.hpp"
#include "nfs/language.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <windows.h>

#include "campaign/police_fleet.hpp"
#include "core/calling_conventions.hpp"
#include "core/code_patch.hpp"
#include "core/game_memory.hpp"
#include "career/frontend_career.hpp"
#include "nfs/frontend_dialog.hpp"
#include "nfs/feng_package.hpp"
#include "nfs/car_select.hpp"
#include "nfs/player_car_database.hpp"
#include "nfs/frontend_database.hpp"
#include "nfs/phone.hpp"
#include "nfs/mw05/native.hpp"
#include "career/police_career_menu.hpp"
#include "career/police_career_profile.hpp"

namespace cpa::career
{
constexpr std::uint32_t invalidKey = game::car_record::InvalidKey;
constexpr std::uint32_t buyAccepted = 0x6F56DDB1u;
constexpr std::uint32_t buyCancelled = 0x6F56DDB2u;

static void* NativeProfile()
{
    return nfs::FrontendDatabaseView::Get().GetUserProfile().GetNativeObject();
}

bool CPoliceGarage::Active()
{
    return menu && menu->HasActivePoliceCareer();
}

bool CPoliceGarage::Dealer()
{
    return Active() && nfs::FrontendDatabaseView::Get().HasMenuMode(game::frontend_mode::PoliceDealer);
}

static const char* Package(void* screen)
{
    return nfs::CarSelectView(screen).GetPackageName();
}

static std::uint32_t SelectedKey(void* screen)
{
    return nfs::CarSelectView(screen).GetSelectedKey();
}

static bool HasReplacementPoliceCar(void* screen)
{
    const auto selected = SelectedKey(screen);
    if (selected == invalidKey)
    {
        return false;
    }
    // Only the selector's visible list can replace a departing service car;
    // hidden racer cars in the shared profile are not candidates.
    auto entries = nfs::CarSelectView(screen).GetEntries();
    nfs::CarSelectEntry entry{};
    while (entries.Next(entry))
    {
        if (entry.key != selected && entry.key != invalidKey && CFrontendCareer::PoliceVehicleIndex(entry.key) <
            kPoliceFleetVehicleCount)
        {
            return true;
        }
    }
    return false;
}

using BuildList = void(CPA_THISCALL*)(void*);
using RecordValue = std::uint32_t(CPA_THISCALL*)(void*);

std::uint32_t CPoliceGarage::Price(void* record)
{
    if (installed && Dealer() && nfs::CarRecordView(record).CanReadKey() && CFrontendCareer::PoliceVehicleIndex(
            nfs::CarRecordView(record).GetKey()
        ) < kPoliceFleetVehicleCount)
    {
        return 0u;
    }
    return reinterpret_cast<RecordValue>(g_pGame->pPlatform->HookInstaller().Garage().priceHook.trampoline)(record);
}

void CPoliceGarage::BuildDealerList(void* screen)
{
    if (!installed || !Dealer() || !Package(screen))
    {
        reinterpret_cast<BuildList>(g_pGame->pPlatform->HookInstaller().Garage().listHook.trampoline)(screen);
        return;
    }
    const nfs::CarSelectView selector(screen);
    const auto keys = career->PreparePoliceDealerCatalog();
    const auto bin = profile->State().ServiceBin();
    std::array<nfs::CarSelectEntry, kPoliceFleetVehicleCount> entries{};
    std::size_t availableCount = 0;
    std::uint32_t missingMask = 0;
    // Slot identities are persisted in fleet masks and must stay unchanged.
    // Sort only the dealer's presentation; lower service ranks have higher bins.
    std::array<std::size_t, kPoliceFleetVehicleCount> order{};
    for (std::size_t i = 0; i < order.size(); ++i)
    {
        order[i] = i;
    }
    const auto& vehicles = g_pGame->pCareer->pFleet->Vehicles();
    std::stable_sort(
        order.begin(),
        order.end(),
        [&](std::size_t left, std::size_t right)
        {
            return vehicles[left].unlockAtBin > vehicles[right].unlockAtBin;
        }
    );
    for (const auto index : order)
    {
        if (keys[index] == invalidKey)
        {
            missingMask |= 1u << index;
            continue;
        }
        entries[availableCount++] = {keys[index], !g_pGame->pCareer->pFleet->IsUnlocked(bin, vehicles[index])};
    }
    if (!selector.ReplaceCatalog(entries.data(), availableCount))
    {
        if (logMessage)
        {
            logMessage("Police dealer unavailable: catalog node allocation failed");
        }
        return;
    }
    if (logMessage)
    {
        char message[160]{};
        std::snprintf(
            message,
            sizeof(message),
            "Police dealer catalog: available=%u missingMask=%X serviceBin=%u",
            static_cast<unsigned>(availableCount),
            static_cast<unsigned>(missingMask),
            static_cast<unsigned>(bin)
        );
        logMessage(message);
    }
    selector.RestoreSelection(availableCount);
}

const char* CPoliceGarage::Text(const char* english, const wchar_t* russian, char* buffer, int size)
{
    lstrcpynA(buffer, english, size);
    const auto& language = *g_pGame->pFrontend->pLanguage;
    if (language.IsLanguage(game::frontend_language::Russian))
    {
        language.EncodeText(russian, buffer, size);
    }
    return buffer;
}

static void* CPA_FASTCALL Sms(void* nativeCareer, void*, unsigned id)
{
    return g_pGame->pPhone->FindMessage(nativeCareer, id);
}

static const char* CPA_FASTCALL Localized(void* nativeContext, std::uint32_t key)
{
    return g_pGame->pFrontend->pLanguage->FindText(key, nativeContext);
}

bool CPoliceGarage::Install(
    CPoliceCareerMenu& m,
    CPoliceCareerProfile& p,
    CFrontendCareer& c,
    void (*logger)(const char*)
)
{
    if (installed)
    {
        return true;
    }
    menu = &m;
    profile = &p;
    career = &c;
    logMessage = logger;
    auto& messages = g_pGame->pCareer->PromotionMessages();
    // Register both providers before making any native entry point reachable.
    if (!messages.Bind(*profile, *menu, *g_pGame->pPhone, *g_pGame->pFrontend->pLanguage))
    {
        if (logger)
        {
            logger("Police promotion message provider registration failed");
        }
        return false;
    }
    auto& hooks = g_pGame->pPlatform->HookInstaller().Garage();
    if (!hooks.Install(
        logger,
        reinterpret_cast<const void*>(&HookBuildDealerList),
        reinterpret_cast<const void*>(&HookPrice),
        reinterpret_cast<const void*>(&Sms),
        reinterpret_cast<const void*>(&Localized),
        kPromotionMessageEnd - 1u
    ))
    {
        messages.Unbind();
        return false;
    }
    g_pGame->pPhone->SetOriginalMessageLookup(hooks.smsHook.trampoline);
    g_pGame->pFrontend->pLanguage->SetOriginalLookup(hooks.languageHook.trampoline);
    installed = true;
    if (logger)
    {
        logger("Police garage, dealer and phone-mail hooks installed");
    }
    return true;
}

bool CPoliceGarage::IsReady()
{
    return installed;
}

bool CPoliceGarage::OnNotify(void* screen, std::uint32_t message)
{
    if (!installed)
    {
        return false;
    }
    // Only the confirmed sale is destructive. Raw PAD_BUTTON0 also reaches
    // Showcase, so neither that input nor its queued request is a sale guard.
    // Native 0x007C1F45 credits cash and deletes the record before selecting
    // the next car; validate the current list immediately before that branch.
    if (Active() && !Dealer() && Package(screen) && message == game::feng_message::SellCar && !HasReplacementPoliceCar(
            screen
        ))
    {
        if (logMessage)
        {
            logMessage("Police sale blocked: no replacement service car in owned list");
        }
        if (!noticeOpen || noticeScreen != screen)
        {
            static constexpr std::size_t kTextCapacity = 256;
            char text[kTextCapacity]{};
            noticeScreen = screen;
            noticeOpen = g_pGame->pFrontend->pDialog->ShowOk(
                Package(screen),
                Text(
                    "You cannot sell your last police vehicle.",
                    L"Нельзя продать последний полицейский автомобиль.",
                    text,
                    sizeof(text)
                )
            );
        }
        return true;
    }
    if (noticeOpen && noticeScreen == screen && message == nfs::CFrontendDialog::DismissedMessage)
    {
        noticeOpen = false;
        return true;
    }
    if (noticeOpen && noticeScreen == screen && (
            message == game::feng_message::PadAccept || message == game::feng_message::ButtonPressed))
    {
        return true;
    }
    if (message == buyCancelled)
    {
        pendingKey = invalidKey;
        return true;
    }
    if (message == buyAccepted)
    {
        const auto key = pendingKey;
        pendingKey = invalidKey;
        if (!Dealer() || screen != pendingScreen || NativeProfile() != pendingProfile || profile->ActiveIdentity() !=
            pendingIdentity || SelectedKey(screen) != key)
        {
            return true;
        }
        menu->RefreshActiveProfile();
        if (!Dealer() || profile->ActiveIdentity() != pendingIdentity)
        {
            return true;
        }
        const auto index = CFrontendCareer::PoliceVehicleIndex(key);
        const auto state = profile->State();
        if (index >= kPoliceFleetVehicleCount || !g_pGame->pCareer->pFleet->IsUnlocked(
                state.ServiceBin(),
                g_pGame->pCareer->pFleet->Vehicles()[index]
            ))
        {
            return true;
        }
        const auto result = career->IssueUnlockedPoliceFleet(
            state.ServiceBin(),
            state.nSelectedServiceCar,
            state.nSelectedRacerCar,
            index
        );
        profile->SynchronizeSelectedCars(result.racerCar, result.serviceCar);
        static constexpr std::size_t kTextCapacity = 256;
        char text[kTextCapacity]{};
        const bool acquired = !result.profileUnavailable && (
                                  (result.issuedVehicleMask | result.existingVehicleMask) & (1u << index));
        noticeScreen = screen;
        noticeOpen = g_pGame->pFrontend->pDialog->ShowOk(
            Package(screen),
            acquired
                ? Text(
                    "Vehicle added to your garage. Price: $0.",
                    L"Автомобиль доступен в вашем гараже. Стоимость: 0.",
                    text,
                    sizeof(text)
                )
                : Text(
                    "The vehicle could not be acquired. Check garage capacity.",
                    L"Не удалось получить автомобиль. Проверьте наличие места в гараже.",
                    text,
                    sizeof(text)
                )
        );
        OnRefresh(screen);
        return true;
    }
    if (!Dealer() || !Package(screen))
    {
        return false;
    }
    // Never forward native purchase confirmation responses: they call
    // CreateNewCareerCar and debit the racer's cash independently of UI locks.
    if (message == game::feng_message::CarSelectPrevious || message == game::feng_message::CarSelectNext)
    {
        return true;
    }
    if (message != game::feng_message::PadAccept && message != game::feng_message::ButtonPressed)
    {
        return false;
    }
    if (pendingKey != invalidKey)
    {
        return true;
    }
    const auto key = SelectedKey(screen);
    const auto index = CFrontendCareer::PoliceVehicleIndex(key);
    static constexpr std::size_t kTextCapacity = 256;
    char text[kTextCapacity]{};
    if (index >= kPoliceFleetVehicleCount || !g_pGame->pCareer->pFleet->IsUnlocked(
            profile->State().ServiceBin(),
            g_pGame->pCareer->pFleet->Vehicles()[index]
        ))
    {
        noticeScreen = screen;
        noticeOpen = g_pGame->pFrontend->pDialog->ShowOk(
            Package(screen),
            Text(
                "This vehicle requires a service promotion.",
                L"Для получения этого автомобиля необходимо повышение по службе.",
                text,
                sizeof(text)
            )
        );
        return true;
    }
    pendingScreen = screen;
    pendingProfile = NativeProfile();
    pendingIdentity = profile->ActiveIdentity();
    pendingKey = key;
    if (!g_pGame->pFrontend->pDialog->ShowYesNo(
        Package(screen),
        Text("Acquire this service vehicle for $0?", L"Получить этот служебный автомобиль за 0?", text, sizeof(text)),
        buyAccepted,
        buyCancelled
    ))
    {
        pendingKey = invalidKey;
    }
    return true;
}

void CPoliceGarage::PrepareRefresh(void* screen)
{
    if (!installed || !Active() || !Package(screen) || !g_pGame->pPlatform->pMemory->IsReadable(
            screen,
            game::layout::CarSelectSelectedNodeExtent
        ))
    {
        return;
    }
    const auto index = CFrontendCareer::PoliceVehicleIndex(SelectedKey(screen));
    if (index >= kPoliceFleetVehicleCount)
    {
        return;
    }
    nfs::CarSelectView(screen).SetSelectedLocked(
        !g_pGame->pCareer->pFleet->IsUnlocked(
            profile->State().ServiceBin(),
            g_pGame->pCareer->pFleet->Vehicles()[index]
        )
    );
}

void CPoliceGarage::OnRefresh(void* screen)
{
    if (!installed)
    {
        return;
    }
    const char* packageName = Package(screen);
    if (!packageName)
    {
        return;
    }
    if (!Active())
    {
        return;
    }
    if (lstrcmpiA(packageName, "Car_Select.fng") == 0)
    {
        displayedCarKey = SelectedKey(screen);
        PresentVehicleArrests(displayedCarKey);
    }
    if (noticeScreen != screen)
    {
        noticeOpen = false;
    }
    if (pendingKey != invalidKey && (pendingScreen != screen || NativeProfile() != pendingProfile))
    {
        pendingKey = invalidKey;
    }
    auto package = g_pGame->pFrontend->GetPackage(packageName);
    if (Dealer())
    {
        package.SetLiteralTextNode(game::garage_widget::DealerPrice, "0");
    }
    const auto index = CFrontendCareer::PoliceVehicleIndex(SelectedKey(screen));
    if (index < kPoliceFleetVehicleCount)
    {
        const bool locked = !g_pGame->pCareer->pFleet->IsUnlocked(
            profile->State().ServiceBin(),
            g_pGame->pCareer->pFleet->Vehicles()[index]
        );
        char text[256]{};
        package.SetLiteralTextNode(
            game::garage_widget::DealerUnlockText,
            locked
                ? Text(
                    "Unlocks after a service promotion",
                    L"Открывается после повышения по службе",
                    text,
                    sizeof(text)
                )
                : ""
        );
    }
}

std::uint32_t CPoliceGarage::RecordCurrentVehicleArrest(float heat)
{
    if (!installed || !Active())
    {
        return 0u;
    }
    const auto nativeProfile = nfs::FrontendDatabaseView::Get().GetUserProfile();
    auto key = invalidKey;
    if (nativeProfile.ReadCurrentCar(key) && CFrontendCareer::PoliceVehicleIndex(key) >= kPoliceFleetVehicleCount)
    {
        key = invalidKey;
    }
    // XP belongs to the player even if the current owned-car key is unavailable.
    return profile->RecordVehicleArrest(key, heat);
}

void CPoliceGarage::OnPackageStarting(const char* packageName)
{
    if (packageName && lstrcmpiA(packageName, "Car_Select.fng") == 0)
    {
        displayedCarKey = invalidKey;
    }
}

void CPoliceGarage::OnPackageReady(const char* packageName)
{
    if (!packageName || lstrcmpiA(packageName, "Car_Select.fng") != 0)
    {
        return;
    }
    // Refresh during startup identifies the carousel selection. CurrentCar
    // identifies the driven car and can belong to a different garage entry.
    PresentVehicleArrests(displayedCarKey);
}

std::uint32_t CPA_FASTCALL CPoliceGarage::HookPrice(void* record, void*)
{
    return g_pGame->pCareer->pGarage->Price(record);
}

void CPA_FASTCALL CPoliceGarage::HookBuildDealerList(void* screen, void*)
{
    g_pGame->pCareer->pGarage->BuildDealerList(screen);
}

void CPoliceGarage::PresentVehicleArrests(std::uint32_t key)
{
    if (!installed || !Active() || Dealer())
    {
        return;
    }
    auto package = g_pGame->pFrontend->GetPackage("Car_Select.fng");
    if (!package.IsLoaded())
    {
        return;
    }
    package.SetObjectVisible(game::garage_widget::HeatGroup, false);    // Heat group.
    package.SetObjectVisible(game::garage_widget::ImpoundGroup, false); // Tow truck and impound crosses.
    // Garage Bounty/Fines nodes are distinct from the dealer Funds/Cost
    // nodes. Native garage refresh writes these at 0x007AE218..0x007AE2B0.
    package.SetObjectVisible(game::garage_widget::FinesLabel, false);   // Fines Due label.
    package.SetObjectVisible(game::garage_widget::FinesValue, false);   // Fines Due value.
    static constexpr std::size_t kLabelCapacity = 128;
    char label[kLabelCapacity]{};
    static constexpr std::size_t kCountCapacity = 24;
    char count[kCountCapacity]{};
    const auto arrests = CFrontendCareer::PoliceVehicleIndex(key) < kPoliceFleetVehicleCount
                             ? profile->VehicleArrests(key)
                             : 0u;
    std::snprintf(count, sizeof(count), "%lu", static_cast<unsigned long>(arrests));
    package.SetLiteralTextNode(game::garage_widget::BountyLabel, Text("Arrests:", L"Аресты:", label, sizeof(label)));
    package.SetLiteralTextNode(game::garage_widget::BountyValue, count);
}
} // namespace cpa::career
