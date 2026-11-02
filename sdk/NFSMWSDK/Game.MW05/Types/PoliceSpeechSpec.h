#pragma once

#include <array>
#include <cstdint>

namespace NFSMWSDK::MW05
{
enum class PoliceSpeechEvent : std::uint8_t
{
    VehicleDescription,
    PrimaryEngage,
    InitialBackup,
    BackupRequest,
    BackupReminder,
    BackupArrived,
    BackupDenied,
    TakePosition,
    PositionReminder,
    AnticipateSuccess,
    AnticipateFailure,
    StrategyFailed,
    StrategyReset,
    IntentToRam,
    EmergencyVehicle,
    UnitDisabled,
    Bailout,
    RoadblockRequest,
    RoadblockReminder,
    RoadblockDenied,
    RoadblockApproach,
    RoadblockEngage,
    RoadblockAverted,
    PursuitApproaching,
    SuspectOutrun,
    Offroad,
    Direction,
    Spotted,
    PursuitUpdate,
    Weather,
    CollisionCivilian,
    Flip,
    Airborne,
    Spin,
    ImpactRear,
    ImpactHeadOn,
    ImpactSide,
    ImpactTbone,
    ArrestBullhorn,
    SpikeStripDeployed,
    Count
};

struct PoliceSpeechSpec
{
    const char* name;
    int slot;
    std::uintptr_t method;
    std::uintptr_t descriptor;
    unsigned arguments;
    unsigned priority;
    bool observeNative;
    std::array<std::uint8_t, 8> signature;
};
} // namespace NFSMWSDK::MW05
