#pragma once

#include <cstddef>
#include <cstdint>

namespace cpa::nfs {

struct PoliceFleetIssueResult final {
    std::uint8_t currentBin = 0;
    std::size_t unlocked = 0;
    std::size_t alreadyIssued = 0;
    std::size_t issued = 0;
    std::size_t unsupported = 0;
    std::size_t failed = 0;
    std::size_t civilianHidden = 0;
    std::size_t civilianAlreadyHidden = 0;
    std::uint32_t existingVehicleMask = 0;
    std::uint32_t issuedVehicleMask = 0;
    std::uint32_t unsupportedVehicleMask = 0;
    std::uint32_t failedVehicleMask = 0;
    std::uint32_t previousCar = 0xFFFFFFFFu;
    std::uint32_t selectedCar = 0xFFFFFFFFu;
    bool profileUnavailable = false;
    bool garageCapacityBlocked = false;
    bool serviceVehicleSelected = false;
};

struct PoliceFleetHideResult final {
    std::size_t hidden = 0;
    std::size_t alreadyHidden = 0;
    std::size_t unsupported = 0;
    std::size_t civilianRestored = 0;
    std::size_t civilianAlreadyVisible = 0;
    std::uint32_t hiddenVehicleMask = 0;
    std::uint32_t unsupportedVehicleMask = 0;
    std::uint32_t previousCar = 0xFFFFFFFFu;
    std::uint32_t selectedCar = 0xFFFFFFFFu;
    bool profileUnavailable = false;
    bool civilianSelected = false;
};

// Narrow adapter over the career frontend database.  It only runs from a
// main-thread career car-list package startup hook; native FE functions must
// never be invoked from the ASI initialization worker.
class CFrontendCareer final {
public:
    static bool IsCareerCarListPackage(const void* package);
    PoliceFleetIssueResult IssueUnlockedPoliceFleet(
        std::uint8_t nPoliceCareerBin,
        std::uint32_t nPreferredServiceCar);
    PoliceFleetHideResult HidePoliceFleetFromCareer();

private:
    void* m_pScopedUserProfile = nullptr;
    std::uint32_t m_lastCivilianCar = 0xFFFFFFFFu;
    std::uint32_t m_lastPoliceCar = 0xFFFFFFFFu;
};

}  // namespace cpa::nfs
