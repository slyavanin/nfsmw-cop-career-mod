#pragma once

#include <cstdint>

namespace cpa {

enum class PoliceCareerRank : std::uint8_t {
    PatrolOfficer,
    SeniorPatrolOfficer,
    PursuitSpecialist,
    FederalTaskForce,
    SergeantMajorCrimes,
};

}  // namespace cpa
