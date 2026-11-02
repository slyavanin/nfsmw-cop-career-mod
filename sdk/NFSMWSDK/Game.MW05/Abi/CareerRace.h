#pragma once
#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct CareerRace final
{
    static constexpr std::uint8_t EventHashSignature[] = {0x56, 0x8B, 0xF1, 0x8B, 0x46, 0x04, 0x85, 0xC0};
    static constexpr std::uint8_t RecordResultSignature[] = {0x83, 0xEC, 0x10, 0xA1, 0x00, 0xE0, 0x91, 0x00};
    static constexpr std::uint8_t IsRivalRaceSignature[] = {0x56, 0x8B, 0xF1, 0x8B, 0x46, 0x04, 0x85, 0xC0};
    static constexpr std::uint8_t BinNumberSignature[] = {0x6A, 0, 0x68, 0x62, 0x30, 0xE2, 0x6C};
    static constexpr std::uint8_t RivalRaceCountSignature[] = {0x6A, 0xFF, 0x68, 0xD8, 0x4B, 0x87, 0x00};
    static constexpr std::uint8_t RivalRaceKeySignature[] = {
        0x8B,
        0x44,
        0x24,
        0x04,
        0x50,
        0x68,
        0xAA,
        0x74,
        0xA1,
        0xD5
    };
    static constexpr std::uint8_t ConstructAbandonedMessageSignature[] = {
        0x51,
        0x56,
        0x8D,
        0x44,
        0x24,
        0x04,
        0x50,
        0x8B,
        0xF1
    };
    static constexpr std::uint8_t SendRaceFlowMessageSignature[] = {0x6A, 0xFF, 0x68, 0x5F, 0xA0, 0x87, 0};
    static constexpr std::uint8_t ConstructUnpauseEventSignature[] = {0x8B, 0xC1, 0xC7, 0x40, 0x04, 0x10, 0, 0, 0};

    static constexpr std::uintptr_t Database = 0x0091E004u;
    static constexpr std::uintptr_t EventHash = 0x005FAB40u;
    static constexpr std::uintptr_t RecordResult = 0x00602320u;
    static constexpr std::uintptr_t IsRivalRace = 0x005FBD90u;
    static constexpr std::uintptr_t BinNumber = 0x005DCEA0u;
    static constexpr std::uintptr_t RivalRaceCount = 0x005D97A0u;
    static constexpr std::uintptr_t RivalRaceKey = 0x00601020u;
    static constexpr std::uintptr_t ConstructAbandonedMessage = 0x00510840u;
    static constexpr std::uintptr_t SendRaceFlowMessage = 0x00654AF0u;
    static constexpr std::uintptr_t ConstructUnpauseEvent = 0x00625870u;
    static constexpr std::uint32_t RaceFlowRecipient = 0x20D60DBFu;
    static constexpr std::size_t DatabaseExtent = 0x40;
    static constexpr std::size_t RecordCount = 0;
    static constexpr std::size_t Records = 0x3C;
    static constexpr std::size_t RecordSize = 0x10u;
    static constexpr std::size_t RecordKey = 0;
    static constexpr std::size_t RecordFlags = 4;
    static constexpr std::size_t WonFlag = 2u;
    static constexpr std::size_t MaximumRecords = 4096u;
    static constexpr std::size_t DatabaseBinsExtent = 0x28;
    static constexpr std::size_t BinCount = 0x20;
    static constexpr std::size_t Bins = 0x24;
    static constexpr std::size_t BinSize = 0x1Cu;
    static constexpr std::size_t BinParent = 0x14;
    static constexpr std::size_t MaximumBins = 32u;
    static constexpr std::size_t ParametersIndex = 4;
    static constexpr std::size_t ParametersAttributes = 8;
    static constexpr std::size_t ParametersParent = 0x0C;
    static constexpr std::size_t IndexExtent = 0x1C;
    static constexpr std::size_t AttributesExtent = 0x14;
    static constexpr std::size_t EventRecordExtent = 0x18;
    static constexpr std::size_t EventRecordKey = 0x14;
    static constexpr std::size_t FirstBlacklistBin = 1;
    static constexpr std::size_t LastBlacklistBin = 15;
    static constexpr std::size_t MaximumRivalRaces = 32u;
    static constexpr std::size_t UnpauseEventSize = 8u;
    static constexpr std::size_t AbandonedMessageWords = 4;
    static constexpr std::size_t MessageAlignment = 4;
};
} // namespace NFSMWSDK::MW05::abi
