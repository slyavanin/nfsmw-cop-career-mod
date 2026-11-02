#pragma once
#include <NFSMWSDK/Game.MW05/Types/PoliceSpeechSpec.h>
#include <NFSMWSDK/Core/NativeFunction.h>
#include <NFSMWSDK/Core/CallingConventions.h>
#include <NFSMWSDK/Game.MW05/Types.h>
#include <array>

namespace NFSMWSDK::MW05::abi
{
struct PoliceSpeech final
{
    // 7197F7..719816: StaticRoadblock_RBApproach submits {actor ID,
    // roadblock has spike belts ? 2 : 1}. Reuse that payload for player belts,
    // which are not owned by the native roadblock manager.
    static constexpr std::uintptr_t SubmitAddress = 0x00713B20;
    static constexpr std::uint8_t SubmitSignature[] = {0x64,0xA1,0,0,0,0,0x6A,0xFF,0x68,0x81,0,0x88,0};
    static constexpr std::uintptr_t ApproachDescriptor = 0x00901D04;
    static constexpr std::uintptr_t ApproachState = 0x00993C60;
    static constexpr std::size_t ActorIdOffset = 0x0C;
    static constexpr NativeFunction<void*(NFSMW_CDECL*)(unsigned, const std::uint32_t*, void*, void*,
        MW05::EAXCop*)> Submit{SubmitAddress};
    static constexpr std::array<std::uint8_t, 8> VehicleDescriptionSignature = {
        0xA1,
        0x90,
        0xCF,
        0x91,
        0x00,
        0x83,
        0xEC,
        0x18
    };
    static constexpr std::array<std::uint8_t, 8> PrimaryEngageSignature = {
        0x83,
        0xEC,
        0x0C,
        0x56,
        0x8B,
        0xF1,
        0x8B,
        0x46
    };
    static constexpr std::array<std::uint8_t, 8> InitialBackupSignature = {
        0xA1,
        0xC8,
        0x3C,
        0x99,
        0x00,
        0x83,
        0xEC,
        0x08
    };
    static constexpr std::array<std::uint8_t, 8> BackupRequestSignature = {
        0x83,
        0xEC,
        0x0C,
        0x56,
        0x8B,
        0xF1,
        0x8B,
        0x06
    };
    static constexpr std::array<std::uint8_t, 8> BackupReminderSignature = {
        0x83,
        0xEC,
        0x0C,
        0x56,
        0x8B,
        0xF1,
        0x8B,
        0x06
    };
    static constexpr std::array<std::uint8_t, 8> BackupArrivedSignature = {
        0x83,
        0xEC,
        0x0C,
        0x56,
        0x8B,
        0xF1,
        0x8B,
        0x46
    };
    static constexpr std::array<std::uint8_t, 8> BackupDeniedSignature = {
        0x83,
        0xEC,
        0x10,
        0x8B,
        0x41,
        0x0C,
        0x51,
        0x68
    };
    static constexpr std::array<std::uint8_t, 8> TakePositionSignature = {
        0xA1,
        0xC8,
        0x3C,
        0x99,
        0x00,
        0x83,
        0xEC,
        0x14
    };
    static constexpr std::array<std::uint8_t, 8> PositionReminderSignature = {
        0xA1,
        0xC8,
        0x3C,
        0x99,
        0x00,
        0x8B,
        0x90,
        0x84
    };
    static constexpr std::array<std::uint8_t, 8> AnticipateSuccessSignature = {
        0x51,
        0x8B,
        0x41,
        0x0C,
        0x51,
        0x68,
        0x8C,
        0x24
    };
    static constexpr std::array<std::uint8_t, 8> AnticipateFailureSignature = {
        0x51,
        0x8B,
        0x41,
        0x0C,
        0x51,
        0x68,
        0xA8,
        0x26
    };
    static constexpr std::array<std::uint8_t, 8> StrategyFailedSignature = {
        0x66,
        0x8B,
        0x54,
        0x24,
        0x04,
        0xA1,
        0xC8,
        0x3C
    };
    static constexpr std::array<std::uint8_t, 8> StrategyResetSignature = {
        0xA1,
        0xC8,
        0x3C,
        0x99,
        0x00,
        0x8B,
        0x90,
        0x84
    };
    static constexpr std::array<std::uint8_t, 8> IntentToRamSignature = {
        0xA1,
        0xC8,
        0x3C,
        0x99,
        0x00,
        0x8B,
        0x90,
        0x84
    };
    static constexpr std::array<std::uint8_t, 8> EmergencyVehicleSignature = {
        0x83,
        0xEC,
        0x08,
        0x56,
        0x8B,
        0x35,
        0xC8,
        0x3C
    };
    static constexpr std::array<std::uint8_t, 8> UnitDisabledSignature = {
        0x83,
        0xEC,
        0x0C,
        0xA1,
        0xC8,
        0x3C,
        0x99,
        0x00
    };
    static constexpr std::array<std::uint8_t, 8> BailoutSignature = {0xA1, 0xC8, 0x3C, 0x99, 0x00, 0x83, 0xEC, 0x08};
    static constexpr std::array<std::uint8_t, 8> RoadblockRequestSignature = {
        0x83,
        0xEC,
        0x0C,
        0x56,
        0x57,
        0x8B,
        0x3D,
        0xC8
    };
    static constexpr std::array<std::uint8_t, 8> RoadblockReminderSignature = {
        0x83,
        0xEC,
        0x08,
        0x56,
        0x8B,
        0xF1,
        0x8B,
        0x46
    };
    static constexpr std::array<std::uint8_t, 8> RoadblockDeniedSignature = {
        0x51,
        0x56,
        0x8B,
        0xF1,
        0x8B,
        0x06,
        0xFF,
        0x90
    };
    static constexpr std::array<std::uint8_t, 8> RoadblockApproachSignature = {
        0x83,
        0xEC,
        0x08,
        0x56,
        0x8B,
        0xF1,
        0x8B,
        0x0D
    };
    static constexpr std::array<std::uint8_t, 8> RoadblockEngageSignature = {
        0x83,
        0xEC,
        0x08,
        0x56,
        0x8B,
        0xF1,
        0x8B,
        0x0D
    };
    static constexpr std::array<std::uint8_t, 8> RoadblockAvertedSignature = {
        0x51,
        0x8B,
        0x41,
        0x0C,
        0x51,
        0x68,
        0xE4,
        0x25
    };
    static constexpr std::array<std::uint8_t, 8> PursuitApproachingSignature = {
        0xA1,
        0xC8,
        0x3C,
        0x99,
        0x00,
        0x83,
        0xEC,
        0x08
    };
    static constexpr std::array<std::uint8_t, 8> SuspectOutrunSignature = {
        0x83,
        0xEC,
        0x08,
        0x8B,
        0x51,
        0x0C,
        0xA1,
        0xC8
    };
    static constexpr std::array<std::uint8_t, 8> OffroadSignature = {0x83, 0xEC, 0x0C, 0x8B, 0x41, 0x0C, 0x8B, 0x54};
    static constexpr std::array<std::uint8_t, 8> DirectionSignature = {0xA1, 0xC8, 0x3C, 0x99, 0x00, 0x83, 0xEC, 0x08};
    static constexpr std::array<std::uint8_t, 8> SpottedSignature = {0x83, 0xEC, 0x08, 0x56, 0x8B, 0xF1, 0x8B, 0x46};
    static constexpr std::array<std::uint8_t, 8> PursuitUpdateSignature = {
        0x51,
        0x8B,
        0x41,
        0x0C,
        0x51,
        0x68,
        0xD8,
        0x26
    };
    static constexpr std::array<std::uint8_t, 8> WeatherSignature = {0x51, 0x8B, 0x41, 0x0C, 0x51, 0x68, 0x6C, 0x23};
    static constexpr std::array<std::uint8_t, 8> CollisionCivilianSignature = {
        0x83,
        0xEC,
        0x08,
        0x8B,
        0x41,
        0x0C,
        0x8B,
        0x54
    };
    static constexpr std::array<std::uint8_t, 8> FlipSignature = {0x83, 0xEC, 0x08, 0x8B, 0x41, 0x0C, 0x8B, 0x54};
    static constexpr std::array<std::uint8_t, 8> AirborneSignature = {0x83, 0xEC, 0x08, 0x8B, 0x41, 0x0C, 0x8B, 0x54};
    static constexpr std::array<std::uint8_t, 8> SpinSignature = {0x83, 0xEC, 0x08, 0x8B, 0x41, 0x0C, 0x8B, 0x54};
    static constexpr std::array<std::uint8_t, 8> ImpactRearSignature = {0x83, 0xEC, 0x08, 0x8B, 0x41, 0x0C, 0x8B, 0x54};
    static constexpr std::array<std::uint8_t, 8> ImpactHeadOnSignature = {
        0x83,
        0xEC,
        0x08,
        0x8B,
        0x41,
        0x0C,
        0x8B,
        0x54
    };
    static constexpr std::array<std::uint8_t, 8> ImpactSideSignature = {0x83, 0xEC, 0x08, 0x8B, 0x41, 0x0C, 0x8B, 0x54};
    static constexpr std::array<std::uint8_t, 8> ImpactTboneSignature = {
        0x83,
        0xEC,
        0x08,
        0x8B,
        0x41,
        0x0C,
        0x8B,
        0x54
    };
    static constexpr std::array<std::uint8_t, 8> ArrestBullhornSignature = {
        0x83,
        0xEC,
        0x08,
        0x56,
        0x8B,
        0xF1,
        0xE8,
        0x65
    };

    static constexpr MW05::PoliceSpeechSpec Reports[] = {
        {"VehicleDescription", 33, 0x718150u, 0x901C1Cu, 0, 1, false, VehicleDescriptionSignature},
        {"PrimaryEngage", 74, 0x718720u, 0x901BFCu, 0, 1, false, PrimaryEngageSignature},
        {"InitialBackup", 37, 0x7185D0u, 0x901C74u, 0, 1, true, InitialBackupSignature},
        {"BackupRequest", 38, 0x718640u, 0x901C84u, 1, 1, true, BackupRequestSignature},
        {"BackupReminder", 60, 0x718690u, 0x901CB4u, 1, 2, true, BackupReminderSignature},
        {"BackupArrived", 61, 0x7186E0u, 0x901CCCu, 0, 1, true, BackupArrivedSignature},
        {"BackupDenied", 59, 0x718790u, 0x901CBCu, 0, 1, true, BackupDeniedSignature},
        {"TakePosition", 41, 0x718850u, 0x901D54u, 1, 2, true, TakePositionSignature},
        {"PositionReminder", 42, 0x718950u, 0x901D5Cu, 0, 2, true, PositionReminderSignature},
        {"AnticipateSuccess", 45, 0x718AA0u, 0x901D74u, 0, 2, true, AnticipateSuccessSignature},
        {"AnticipateFailure", 46, 0x718AD0u, 0x901D6Cu, 0, 2, true, AnticipateFailureSignature},
        {"StrategyFailed", 47, 0x718CC0u, 0x901D7Cu, 1, 2, true, StrategyFailedSignature},
        {"StrategyReset", 48, 0x718D50u, 0x901D84u, 1, 2, true, StrategyResetSignature},
        {"IntentToRam", 62, 0x718A30u, 0x901E5Cu, 0, 1, true, IntentToRamSignature},
        {"EmergencyVehicle", 63, 0x718540u, 0x901E4Cu, 1, 0, true, EmergencyVehicleSignature},
        {"UnitDisabled", 64, 0x719450u, 0x901E44u, 1, 0, true, UnitDisabledSignature},
        {"Bailout", 65, 0x719500u, 0x901E64u, 0, 0, true, BailoutSignature},
        {"RoadblockRequest", 86, 0x7196C0u, 0x901CD4u, 0, 1, true, RoadblockRequestSignature},
        {"RoadblockReminder", 87, 0x719750u, 0x901CDCu, 0, 2, true, RoadblockReminderSignature},
        {"RoadblockDenied", 88, 0x719790u, 0x901CE4u, 0, 1, true, RoadblockDeniedSignature},
        {"RoadblockApproach", 89, 0x7197D0u, 0x901D04u, 0, 1, true, RoadblockApproachSignature},
        {"RoadblockEngage", 90, 0x719830u, 0x901D0Cu, 1, 1, true, RoadblockEngageSignature},
        {"RoadblockAverted", 92, 0x719890u, 0x901D14u, 0, 1, true, RoadblockAvertedSignature},
        {"PursuitApproaching", 91, 0x7198C0u, 0x901CFCu, 0, 1, true, PursuitApproachingSignature},
        {"SuspectOutrun", 50, 0x718F80u, 0x901E04u, 0, 3, true, SuspectOutrunSignature},
        {"Offroad", 84, 0x719AC0u, 0x901E8Cu, 2, 3, true, OffroadSignature},
        {"Direction", 81, 0x719A20u, 0x901EB4u, 0, 3, true, DirectionSignature},
        {"Spotted", 80, 0x7199D0u, 0x901E94u, 0, 3, true, SpottedSignature},
        {"PursuitUpdate", 57, 0x7194D0u, 0x901DD4u, 0, 3, true, PursuitUpdateSignature},
        {"Weather", 85, 0x719B00u, 0x901EA4u, 0, 3, true, WeatherSignature},
        {"CollisionCivilian", 129, 0x719360u, 0x901DACu, 1, 1, true, CollisionCivilianSignature},
        {"Flip", 98, 0x719390u, 0x901DC4u, 1, 1, true, FlipSignature},
        {"Airborne", 99, 0x7193C0u, 0x901DBCu, 1, 2, true, AirborneSignature},
        {"Spin", 100, 0x7193F0u, 0x901DB4u, 1, 2, true, SpinSignature},
        {"ImpactRear", 94, 0x7199A0u, 0x901F2Cu, 1, 1, true, ImpactRearSignature},
        {"ImpactHeadOn", 95, 0x719910u, 0x901F34u, 1, 1, true, ImpactHeadOnSignature},
        {"ImpactSide", 96, 0x719970u, 0x901F3Cu, 1, 1, true, ImpactSideSignature},
        {"ImpactTbone", 97, 0x719940u, 0x901F44u, 1, 1, true, ImpactTboneSignature},
        {"ArrestBullhorn", 77, 0x718E60u, 0x901D8Cu, 0, 0, false, ArrestBullhornSignature},
        {"SpikeStripDeployed", 89, 0x7197D0u, ApproachDescriptor, 0, 1, false, RoadblockApproachSignature},
    };
    static_assert(sizeof(Reports) / sizeof(*Reports) == static_cast<unsigned>(MW05::PoliceSpeechEvent::Count));
};
} // namespace NFSMWSDK::MW05::abi
