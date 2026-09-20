#pragma once

#include "platform/mw05/types.hpp"
#include "pursuit/pursuit.hpp"
#include "world/world_vehicle_ref.hpp"

#include <array>

namespace cpa::runtime
{
struct BackupState
{
    native::IPursuit* m_pBackupPursuit = nullptr;
    WorldVehicleRef target;
    std::array<WorldVehicleRef, 20> participants{};
    int participantCount = 0;
    nfs::PursuitStatus speechStatus = nfs::PursuitStatus::Unknown;
    bool observingManagerUpdate = false;
    bool requestObserved = false;
    bool modelReturned = false;
    bool placementObserved = false;
    bool placementSucceeded = false;
    bool requestStateValid = false;
    nfs::PursuitRuntimeState requestState;
    char requestedModel[32]{};
    char lastDiagnostic[512]{};
};
} // namespace cpa::runtime
