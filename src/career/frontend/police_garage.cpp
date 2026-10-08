#include "career/frontend/police_garage.hpp"
#include "game/game.hpp"

#include <cstddef>
#include "platform/mw05/executable_profile.hpp"
#include "career/career_constants.hpp"
#include "platform/mw05/constants.hpp"
#include "platform/mw05/layouts.hpp"
#include "platform/mw05/addresses.hpp"
#include "platform/x86.hpp"
#include "frontend/language.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <windows.h>

#include "career/police_fleet.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/code_patch.hpp"
#include "platform/game_memory.hpp"
#include "career/frontend/frontend_career.hpp"
#include "frontend/frontend_dialog.hpp"
#include "frontend/feng_package.hpp"
#include "career/frontend/car_select.hpp"
#include "career/player_car_database.hpp"
#include "frontend/frontend_database.hpp"
#include "career/phone.hpp"
#include "platform/mw05/native.hpp"
#include "career/frontend/police_career_menu.hpp"
#include "career/police_career_profile.hpp"

namespace cpa::career
{
constexpr std::uint32_t invalidKey = game::car_record::InvalidKey;

static void* NativeProfile()
{
    return nfs::FrontendDatabaseView::Get().GetUserProfile().GetNativeObject();
}

bool CPoliceGarage::Active()
{
    return menu && g_pGame->pCareer->HasActivePoliceCareer();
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

static bool HasReplacementServiceCar(void* screen)
{
    const auto selected = SelectedKey(screen);
    if (selected == invalidKey)
    {
        return false;
    }
    // The owned selector includes undercover cars as well as fleet models.
    auto entries = nfs::CarSelectView(screen).GetEntries();
    nfs::CarSelectEntry entry{};
    while (entries.Next(entry))
    {
        if (entry.key != selected && entry.key != invalidKey && !entry.locked)
        {
            return true;
        }
    }
    return false;
}

using BuildList = void(CPA_THISCALL*)(void*);

bool CPoliceGarage::OverrideCarPrice(nfs::CarRecordView record, std::uint32_t& price)
{
    auto& garage = *g_pGame->pCareer->pGarage;
    if (!garage.installed || !garage.Dealer() || !record.CanReadKey() || CFrontendCareer::ActivePoliceVehicleIndex(
            record.GetKey()
        ) >= kPoliceFleetVehicleCount)
    {
        return false;
    }
    price = 0;
    return true;
}

bool CPoliceGarage::OverridePartPrice(nfs::CarCustomizeManagerView, nfs::SelectablePartView, int& price)
{
    auto& garage = *g_pGame->pCareer->pGarage;
    if (!garage.installed || !garage.Active() || !nfs::FrontendDatabaseView::Get().HasMenuMode(
            game::frontend_mode::MainMenuSubA
        ))
    {
        return false;
    }
    price = 0;
    return true;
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
        if (!vehicles[index].modelName || !vehicles[index].modelName[0])
            continue;
        if (keys[index] == invalidKey)
        {
            missingMask |= 1u << index;
            continue;
        }
        entries[availableCount++] = {keys[index], !g_pGame->pCareer->pFleet->IsUnlocked(bin, vehicles[index])};
    }
    if (!g_pGame->pHUD->ReplaceCarSelectCatalog(screen, entries.data(), availableCount))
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
    if (!messages.Bind(*profile, *g_pGame->pCareer, *g_pGame->pPhone, *g_pGame->pFrontend->pLanguage))
    {
        if (logger)
        {
            logger("Police promotion message provider registration failed");
        }
        return false;
    }
    if (!nfs::VehiclePrices::SetCarPriceOverride(&OverrideCarPrice) || !nfs::VehiclePrices::SetPartPriceOverride(
            &OverridePartPrice
        ))
    {
        nfs::VehiclePrices::SetCarPriceOverride(nullptr);
        nfs::VehiclePrices::SetPartPriceOverride(nullptr);
        messages.Unbind();
        if (logger)
        {
            logger("Police vehicle/part pricing unavailable: native price hook rejected");
        }
        return false;
    }
    auto& hooks = g_pGame->pPlatform->HookInstaller().Garage();
    if (!hooks.Install(
        logger,
        reinterpret_cast<const void*>(&HookBuildDealerList),
        reinterpret_cast<const void*>(&Sms),
        reinterpret_cast<const void*>(&Localized),
        kPromotionMessageEnd - 1u
    ))
    {
        nfs::VehiclePrices::SetCarPriceOverride(nullptr);
        nfs::VehiclePrices::SetPartPriceOverride(nullptr);
        messages.Unbind();
        return false;
    }
    g_pGame->pPhone->SetOriginalMessageLookup(hooks.smsHook.trampoline);
    g_pGame->pFrontend->pLanguage->SetOriginalLookup(hooks.languageHook.trampoline);
    g_pGame->pCareer->pPerformance->Install(logger);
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
    if (g_pGame->pFrontend->pDialog->HandleResponse(Package(screen), screen, message)) return true;
    if (GuardServiceVehicleSale(screen, message) || HandleNotice(screen, message))
    {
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
    return RequestVehicleAcquisition(screen);
}

bool CPoliceGarage::GuardServiceVehicleSale(void* screen, std::uint32_t message)
{
    // Only the confirmed sale is destructive. Raw PAD_BUTTON0 also reaches
    // Showcase, so neither that input nor its queued request is a sale guard.
    // Native 0x007C1F45 credits cash and deletes the record before selecting
    // the next car; validate the current list immediately before that branch.
    if (Active() && !Dealer() && Package(screen) && message == game::feng_message::SellCar && !HasReplacementServiceCar(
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
            nfs::OkDialog dialog;
            dialog.id = "last_service_vehicle";
            dialog.ownerPackage = Package(screen);
            dialog.text = Text(
                    "You cannot sell your last available service vehicle.",
                    L"Нельзя продать последний доступный автомобиль для службы.",
                    text,
                    sizeof(text)
                );
            dialog.onOk = [this](void*) { noticeOpen = false; };
            dialog.onDismiss = dialog.onOk;
            dialog.onInvalidated = [this] { noticeOpen = false; };
            const auto dialogRequest = g_pGame->pFrontend->pDialog->ShowOk(dialog);
            noticeOpen = dialogRequest.Accepted();
        }
        return true;
    }
    return false;
}

bool CPoliceGarage::HandleNotice(void* screen, std::uint32_t message)
{
    if (noticeOpen && noticeScreen == screen && (
            message == game::feng_message::PadAccept || message == game::feng_message::ButtonPressed))
    {
        return true;
    }
    return false;
}

bool CPoliceGarage::MatchesAcquisition(void* screen, const PendingVehicleAcquisition& request)
{
    return request.key != invalidKey && Dealer() && screen == request.screen && NativeProfile() == request.nativeProfile
           && profile->ActiveIdentity() == request.identity && SelectedKey(screen) == request.key;
}

bool CPoliceGarage::ConfirmVehicleAcquisition(void* screen)
{
    const auto request = pendingAcquisition;
    pendingAcquisition = {};
    const auto key = request.key;
    if (!MatchesAcquisition(screen, request))
    {
        return true;
    }
    menu->RefreshActiveProfile();
    if (!MatchesAcquisition(screen, request))
    {
        return true;
    }
    const auto index = CFrontendCareer::ActivePoliceVehicleIndex(key);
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
    if (result.garageReady)
        profile->SynchronizeSelectedCars(result.racerCar, result.serviceCar);
    static constexpr std::size_t kTextCapacity = 256;
    char text[kTextCapacity]{};
    const bool acquired = result.garageReady && (
                              (result.issuedVehicleMask | result.existingVehicleMask) & (1u << index));
    noticeScreen = screen;
    nfs::OkDialog dialog;
    dialog.id = "vehicle_acquisition_result";
    dialog.ownerPackage = Package(screen);
    dialog.text = acquired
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
            );
    dialog.onOk = [this](void*) { noticeOpen = false; };
    dialog.onDismiss = dialog.onOk;
    dialog.onInvalidated = [this] { noticeOpen = false; };
    const auto dialogRequest = g_pGame->pFrontend->pDialog->ShowOk(dialog);
    noticeOpen = dialogRequest.Accepted();
    OnRefresh(screen);
    return true;
}

bool CPoliceGarage::RequestVehicleAcquisition(void* screen)
{
    if (pendingAcquisition.key != invalidKey)
    {
        return true;
    }
    const auto key = SelectedKey(screen);
    const auto index = CFrontendCareer::ActivePoliceVehicleIndex(key);
    static constexpr std::size_t kTextCapacity = 256;
    char text[kTextCapacity]{};
    if (index >= kPoliceFleetVehicleCount || !g_pGame->pCareer->pFleet->IsUnlocked(
            profile->State().ServiceBin(),
            g_pGame->pCareer->pFleet->Vehicles()[index]
        ))
    {
        noticeScreen = screen;
        nfs::OkDialog dialog;
        dialog.id = "service_promotion_required";
        dialog.ownerPackage = Package(screen);
        dialog.text = Text(
                "This vehicle requires a service promotion.",
                L"Для получения этого автомобиля необходимо повышение по службе.",
                text,
                sizeof(text)
            );
        dialog.onOk = [this](void*) { noticeOpen = false; };
        dialog.onDismiss = dialog.onOk;
        dialog.onInvalidated = [this] { noticeOpen = false; };
        const auto dialogRequest = g_pGame->pFrontend->pDialog->ShowOk(dialog);
        noticeOpen = dialogRequest.Accepted();
        return true;
    }
    pendingAcquisition.screen = screen;
    pendingAcquisition.nativeProfile = NativeProfile();
    pendingAcquisition.identity = profile->ActiveIdentity();
    pendingAcquisition.key = key;
    nfs::YesNoDialog dialog;
    dialog.id = "acquire_service_vehicle";
    dialog.ownerPackage = Package(screen);
    dialog.text = Text("Acquire this service vehicle for $0?", L"Получить этот служебный автомобиль за 0?", text, sizeof(text));
    dialog.onYes = [this](void* owner) { ConfirmVehicleAcquisition(owner); };
    dialog.onNo = [this](void*) { pendingAcquisition = {}; };
    dialog.onDismiss = dialog.onNo;
    dialog.onInvalidated = [this] { pendingAcquisition = {}; };
    const auto dialogRequest = g_pGame->pFrontend->pDialog->ShowYesNo(dialog);
    if (!dialogRequest.Accepted())
    {
        pendingAcquisition = {};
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
    const auto index = CFrontendCareer::ActivePoliceVehicleIndex(SelectedKey(screen));
    if (index >= kPoliceFleetVehicleCount)
    {
        return;
    }
    nfs::CarSelectView(screen).SetSelectedLocked(
        Dealer() && !g_pGame->pCareer->pFleet->IsUnlocked(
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
    if (pendingAcquisition.key != invalidKey && (
            pendingAcquisition.screen != screen || NativeProfile() != pendingAcquisition.nativeProfile))
    {
        pendingAcquisition = {};
    }
    auto package = g_pGame->pFrontend->GetPackage(packageName);
    if (Dealer())
    {
        package.SetLiteralTextNode(game::garage_widget::DealerPrice, "0");
    }
    const auto index = CFrontendCareer::ActivePoliceVehicleIndex(SelectedKey(screen));
    if (index < kPoliceFleetVehicleCount)
    {
        const bool locked = Dealer() && !g_pGame->pCareer->pFleet->IsUnlocked(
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
    if (!installed || !Active() || g_pGame->pRace->GetStatus().GetContext() != nfs::RaceContext::Career)
    {
        return 0u;
    }
    const auto nativeProfile = nfs::FrontendDatabaseView::Get().GetUserProfile();
    auto key = invalidKey;
    if (!nativeProfile.ReadCurrentCar(key))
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
    const auto arrests = key != invalidKey ? profile->VehicleArrests(key) : 0u;
    std::snprintf(count, sizeof(count), "%lu", static_cast<unsigned long>(arrests));
    package.SetLiteralTextNode(game::garage_widget::BountyLabel, Text("Arrests:", L"Аресты:", label, sizeof(label)));
    package.SetLiteralTextNode(game::garage_widget::BountyValue, count);
}
} // namespace cpa::career
