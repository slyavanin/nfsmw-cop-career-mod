#pragma once
#include "ui/frontend/frontend_listener.hpp"
#include "platform/mw05/types.hpp"
#include "vehicle/vehicle_prices.hpp"

#include <cstdint>
#include <atomic>
#include "platform/calling_conventions.hpp"
#include "platform/mw05/constants.hpp"

namespace cpa::career
{
class CPoliceCareerMenu;
class CPoliceCareerProfile;
class CFrontendCareer;

// Native frontend hooks; all database/UI work happens on the frontend thread.
class CPoliceGarage final : public IFrontendListener
{
public:
    CPoliceGarage() = default;
    CPoliceGarage(const CPoliceGarage&) = delete;
    CPoliceGarage& operator=(const CPoliceGarage&) = delete;
    bool Install(CPoliceCareerMenu&, CPoliceCareerProfile&, CFrontendCareer&, void (*log)(const char*));
    bool IsReady();
    bool OnNotify(void* screen, std::uint32_t message);
    void PrepareRefresh(void* screen);
    void OnRefresh(void* screen);
    std::uint32_t RecordCurrentVehicleArrest(float heat);
    void OnPackageStarting(const char* packageName);
    void OnPackageReady(const char* packageName);

    void OnFrontendPackageStarting(const char* name) override
    {
        OnPackageStarting(name);
    }

    void OnFrontendPackageReady(const char* name) override
    {
        OnPackageReady(name);
    }

private:
    static bool OverrideCarPrice(nfs::CarRecordView record, std::uint32_t& price);
    static bool OverridePartPrice(nfs::CarCustomizeManagerView manager, nfs::SelectablePartView part, int& price);
    static void CPA_FASTCALL HookBuildDealerList(void* screen, void*);
    bool IsActive();
    bool IsDealer();
    void BuildDealerList(void* screen);
    const char* GetText(const char* english, const wchar_t* russian, char* buffer, int size);
    CPoliceCareerMenu* menu = nullptr;
    CPoliceCareerProfile* profile = nullptr;
    CFrontendCareer* career = nullptr;
    void (*logMessage)(const char*) = nullptr;
    std::atomic<bool> installed{false};

    struct PendingVehicleAcquisition
    {
        void* screen = nullptr;
        void* nativeProfile = nullptr;
        std::uint32_t key = game::car_record::InvalidKey;
        std::uint32_t identity = 0u;
    };

    PendingVehicleAcquisition pendingAcquisition;
    bool GuardServiceVehicleSale(void* screen, std::uint32_t message);
    bool HandleNotice(void* screen, std::uint32_t message);
    bool ConfirmVehicleAcquisition(void* screen);
    bool RequestVehicleAcquisition(void* screen);
    bool MatchesAcquisition(void* screen, const PendingVehicleAcquisition& request);
    bool noticeOpen = false;
    void* noticeScreen = nullptr;
    std::uint32_t displayedCarKey = game::car_record::InvalidKey;
    void PresentVehicleArrests(std::uint32_t key);
};
} // namespace cpa::career
