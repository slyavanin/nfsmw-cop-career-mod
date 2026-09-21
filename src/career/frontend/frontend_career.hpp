#pragma once
#include "platform/mw05/types.hpp"

#include "career/police_fleet.hpp"

#include "platform/mw05/constants.hpp"

#include <cstddef>
#include <cstdint>
#include <array>

namespace cpa::nfs
{
class PlayerCarDatabaseView;
struct CareerCarContext;
} // namespace cpa::nfs

namespace cpa::career
{
struct PoliceFleetIssueResult final
{
    std::uint8_t currentBin = 0;
    std::size_t unlocked = 0;
    std::size_t alreadyIssued = 0;
    std::size_t issued = 0;
    std::size_t unsupported = 0;
    std::size_t failed = 0;
    std::size_t civilianRestored = 0;
    std::size_t civilianAlreadyVisible = 0;
    std::uint32_t existingVehicleMask = 0;
    std::uint32_t issuedVehicleMask = 0;
    std::uint32_t unsupportedVehicleMask = 0;
    std::uint32_t failedVehicleMask = 0;
    std::uint32_t previousCar = game::car_record::InvalidKey;
    std::uint32_t selectedCar = game::car_record::InvalidKey;
    std::uint32_t racerCar = game::car_record::InvalidKey;
    std::uint32_t serviceCar = game::car_record::InvalidKey;
    bool profileUnavailable = false;
    bool garageCapacityBlocked = false;
    bool serviceVehicleSelected = false;
};

struct PoliceFleetHideResult final
{
    std::size_t hidden = 0;
    std::size_t alreadyHidden = 0;
    std::size_t unsupported = 0;
    std::size_t civilianRestored = 0;
    std::size_t civilianAlreadyVisible = 0;
    std::uint32_t hiddenVehicleMask = 0;
    std::uint32_t unsupportedVehicleMask = 0;
    std::uint32_t previousCar = game::car_record::InvalidKey;
    std::uint32_t selectedCar = game::car_record::InvalidKey;
    std::uint32_t racerCar = game::car_record::InvalidKey;
    std::uint32_t serviceCar = game::car_record::InvalidKey;
    bool profileUnavailable = false;
    bool civilianSelected = false;
};

// Narrow adapter over the career frontend database. It runs only on the
// frontend/main thread, either immediately before a native menu transition or
// from the career car-list package startup hook. Native FE functions must
// never be invoked from the ASI initialization worker.
class CFrontendCareer final
{
public:
    static bool IsCareerCarListPackage(const void* package);
    PoliceFleetIssueResult IssueUnlockedPoliceFleet(
        std::uint8_t nPoliceCareerBin,
        std::uint32_t nPreferredServiceCar,
        std::uint32_t nPreferredRacerCar,
        std::size_t purchaseIndex = static_cast<std::size_t>(-1)
    );
    // Catalog records are stock model sources; ownership uses separate career records.
    std::array<std::uint32_t, kPoliceFleetVehicleCount> PreparePoliceDealerCatalog();
    static std::size_t PoliceVehicleIndex(std::uint32_t carKey);
    PoliceFleetHideResult HidePoliceFleetFromCareer(
        std::uint32_t nPreferredRacerCar,
        std::uint32_t nPreferredServiceCar
    );

private:
    struct FleetUpdatePlan;
    void InspectFleetRecords(
        const nfs::PlayerCarDatabaseView& records,
        std::uint32_t currentCar,
        std::size_t purchaseIndex,
        FleetUpdatePlan& plan,
        PoliceFleetIssueResult& result);
    void PlanServiceVehicleSelection(
        const nfs::PlayerCarDatabaseView& records,
        std::uint32_t currentCar,
        FleetUpdatePlan& plan,
        PoliceFleetIssueResult& result);
    void RestrictFleetCreationToCapacity(
        const nfs::PlayerCarDatabaseView& records, FleetUpdatePlan& plan, PoliceFleetIssueResult& result);
    void PlanFleetRestoration(const nfs::PlayerCarDatabaseView& records, FleetUpdatePlan& plan);
    FleetUpdatePlan BuildFleetUpdatePlan(
        const nfs::PlayerCarDatabaseView& records,
        std::uint32_t currentCar,
        std::size_t purchaseIndex,
        PoliceFleetIssueResult& result);
    void ApplyFleetUpdatePlan(
        const nfs::CareerCarContext& context,
        const nfs::PlayerCarDatabaseView& records,
        FleetUpdatePlan& plan,
        PoliceFleetIssueResult& result);
    void SelectServiceVehicle(
        const nfs::CareerCarContext& context, FleetUpdatePlan& plan, PoliceFleetIssueResult& result);
    native::UserProfile* m_pScopedUserProfile = nullptr;
    std::uint32_t m_profileIdentity = 0u;
    bool m_policeBranchActive = false;
    std::uint32_t m_lastCivilianCar = game::car_record::InvalidKey;
    std::uint32_t m_lastPoliceCar = game::car_record::InvalidKey;
};
} // namespace cpa::career
