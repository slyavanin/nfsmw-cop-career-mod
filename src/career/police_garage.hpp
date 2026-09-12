#pragma once

#include <cstdint>

namespace cpa::career
{
class CPoliceCareerMenu;
class CPoliceCareerProfile;
class CFrontendCareer;

// Native frontend hooks; all database/UI work happens on the frontend thread.
class CPoliceGarage final
{
public:
    static bool Install(CPoliceCareerMenu&, CPoliceCareerProfile&, CFrontendCareer&, void (*log)(const char*));
    static bool IsReady();
    static bool OnNotify(void* screen, std::uint32_t message);
    static void PrepareRefresh(void* screen);
    static void OnRefresh(void* screen);
    static void DeliverPromotionMail();
    static std::uint32_t RecordCurrentVehicleArrest(float heat);
    static void OnPackageReady(const char* packageName);

private:
    static void PresentVehicleArrests(std::uint32_t key);
};
} // namespace cpa::career
