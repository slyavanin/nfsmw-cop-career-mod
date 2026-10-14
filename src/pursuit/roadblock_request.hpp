#pragma once
#include "world/world_vehicle_ref.hpp"
#include "platform/mw05/types.hpp"
#include <cstdint>

namespace cpa
{
enum class RoadblockRequestResult { Pending, Deployed, NoTarget, Busy, AlreadyActive, Denied, Cancelled, NoResources };
enum class RoadblockRequestPhase { None, Preparing, Placing };

// One player request. Native pursuit views are reacquired from the target each poll.
class RoadblockRequest final
{
public:
    RoadblockRequestResult Begin(WorldVehicleRef source, std::uint32_t maximumRaceBlocks);
    RoadblockRequestResult Poll(std::uint32_t elapsedMs);
    bool TryConsume(native::IPursuit* pursuit, int& request);
    bool BeginPlacement(native::AICopManager* manager, native::IPursuit* pursuit, int request);
    bool AllowVehicleSpawning(void* service, bool isDespawn, bool nativeResult, const void* caller);
    bool ProtectRoadblockVehicle(native::AICopManager* manager, native::IVehicle* vehicle);
    void CompletePlacement(bool placed);
    void BeginManagerUpdate();
    void CompleteManagerUpdate();
    void Cancel();
    RoadblockRequestPhase GetPhase() const { return m_phase; }
    std::uint32_t GetRemainingMs() const;
    void ResetWorld() { *this = {}; }
private:
    bool IsContextValid() const;
    bool IsProtectedRoadblockActive() const;
    bool CanReplaceCurrentBlock(native::IPursuit* pursuit) const;
    void RestoreDisplacedBlock();
    void ClearRequest();
    void Finish(RoadblockRequestResult result);
    WorldVehicleRef m_source{}, m_target{};
    std::uint64_t m_operation = 0;
    std::uintptr_t m_pursuitIdentity = 0; // Equality only; never dereferenced.
    std::uint32_t m_age = 0;
    RoadblockRequestPhase m_phase = RoadblockRequestPhase::None;
    RoadblockRequestResult m_result = RoadblockRequestResult::Denied;
    bool m_inManagerUpdate = false;
    void* m_placementService = nullptr;
    std::uint32_t m_placementThread = 0;
    std::uint32_t m_placementAttempts = 0;
    std::uint32_t m_placementGateCalls = 0;
    std::uint32_t m_placementGateOverrides = 0;
    std::uint32_t m_despawnGateCalls = 0;
    std::uint32_t m_despawnGateDenied = 0;
    std::uint32_t m_lastPlacementLog = 0;
    bool m_nativePlaced = false;
    std::uint32_t m_postPlacementUpdates = 0;
    std::uint32_t m_lastAppearanceLog = 0;
    native::IVehicle* m_activeBefore[32]{};
    native::IVehicle* m_placementVehicles[8]{};
    std::uint32_t m_activeBeforeCount = 0;
    std::uint32_t m_placementVehicleCount = 0;
    bool m_beforeSnapshotComplete = true;
    native::IVehicle* m_protectedVehicles[32]{};
    WorldVehicleRef m_protectedReferences[32]{};
    std::uint32_t m_protectedVehicleCount = 0;
    std::uintptr_t m_protectedPursuitIdentity = 0;
    native::GRaceParameters* m_protectedRaceEvent = nullptr;
    std::uint64_t m_protectedOperation = 0;
    std::uint32_t m_protectedWorldGeneration = 0;
    std::uint32_t m_protectedRemovals = 0;
    native::IRoadBlock* m_ownedCurrentBlock = nullptr;
    std::uintptr_t m_ownedCurrentPursuit = 0;
    native::IRoadBlock* m_displacedBlock = nullptr;
    native::GRaceParameters* m_countedRaceEvent = nullptr;
    std::uint32_t m_countedWorldGeneration = 0;
    std::uint32_t m_placedRaceBlocks = 0;
    std::uint32_t m_maximumRaceBlocks = 0;
    bool m_despawnDeniedBeforeRemoval = false;
    std::uint32_t m_despawnGateThread = 0;
};
}
