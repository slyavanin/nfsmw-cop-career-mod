#pragma once
#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct PoliceRadioObservers final
{
    // Native request/reply submissions in RoadblockFlow::ReportRequest.
    static constexpr std::uintptr_t RoadblockReplyCalls[2] = {0x71B072, 0x71B0ED};
    static constexpr std::uint8_t RoadblockReplyCallSignatures[2][5] = {
        {0xE8, 0xC9, 0xC6, 0xFF, 0xFF}, {0xE8, 0x4E, 0xC6, 0xFF, 0xFF}
    };
    static constexpr std::uint8_t CollisionDriverQuerySignature[7] = {0x8B, 0x10, 0x8B, 0xC8, 0xFF, 0x52, 0x58};
    static constexpr std::uint8_t CollisionFirstParticipantSignature[7] = {0xE8, 0xAA, 0x59, 0xCE, 0xFF};
    static constexpr std::uint8_t CollisionSecondParticipantSignature[7] = {0xE8, 0x8E, 0x59, 0xCE, 0xFF};

    static constexpr std::uint8_t RolloverObserverSignature[] = {
        0x83,
        0xEC,
        0x10,
        0x56,
        0x8B,
        0x35,
        0xC8,
        0x3C,
        0x99,
        0x00
    };
    static constexpr std::uint8_t RolloverPlayerQuerySignature[] = {0x8B, 0x11, 0xFF, 0x52, 0x04};
    static constexpr std::uint8_t TireEventSourceSignature[] = {0x6A, 0xFF, 0x68, 0xA8, 0x95, 0x87, 0x00};
    static constexpr std::uint8_t ReportTireDamageSignature[] = {0x56, 0x8B, 0xF1, 0x8B, 0x86, 0x08, 0x02, 0x00, 0x00};
    static constexpr std::uint8_t AirborneSourceSignature[] = {
        0x55,
        0x8B,
        0xEC,
        0x83,
        0xE4,
        0xF0,
        0x81,
        0xEC,
        0x84,
        0x00,
        0x00,
        0x00
    };
    static constexpr std::uint8_t CollisionObserverSignature[] = {
        0x64,
        0xA1,
        0x00,
        0x00,
        0x00,
        0x00,
        0x6A,
        0xFF,
        0x68,
        0xB8,
        0x02,
        0x88,
        0x00,
        0x50
    };

    static constexpr std::size_t TireEventSimable = 0x08;
    static constexpr std::size_t CollisionFirstSimable = 0x3C;
    static constexpr std::size_t CollisionSecondSimable = 0x4C;

    static constexpr std::uintptr_t TireEventSource = 0x63BCC0u;
    static constexpr std::uintptr_t ReportTireDamage = 0x7132A0u;
    static constexpr std::uintptr_t SimableEquals = 0x401F50u;
    static constexpr std::uintptr_t AirborneSource = 0x479F80u;
    static constexpr std::uintptr_t CollisionDriverQuery = 0x71BC76u;
    static constexpr std::uintptr_t CollisionFirstParticipant = 0x71C5A1u;
    static constexpr std::uintptr_t CollisionSecondParticipant = 0x71C5BDu;
    static constexpr std::uintptr_t CollisionObserver = 0x71B990u;
    static constexpr std::uintptr_t SimulationTick = 0x925AE8u;
    static constexpr std::uintptr_t RolloverObserver = 0x70A760u;
    static constexpr std::uintptr_t RolloverPlayerQuery = 0x70A797u;
    static constexpr std::size_t RolloverStartTick = 0x38;
    static constexpr std::size_t PlayerSimableSlot = 1;
};
} // namespace NFSMWSDK::MW05::abi
