#pragma once
#include <NFSMWSDK/Game.MW05/Layouts.h>
#include <cstdint>
#include <cstddef>

namespace NFSMWSDK::MW05::abi
{
struct SoundAI final
{
    static constexpr std::uintptr_t RoadblockReplyEvent = 0x00901CECu;
    static constexpr std::uint8_t DescribeVehiclePaintSignature[] = {
        0x83,
        0xEC,
        0x08,
        0x53,
        0x56,
        0x8B,
        0x74,
        0x24,
        0x14,
        0x8B,
        0x06
    };
    static constexpr std::uint8_t AllocateSignature[] = {0xE9, 0xFB, 0x3B, 0x17, 0x00};
    static constexpr std::uint8_t StreetSpeechIdSignature[] = {0x66, 0x8B, 0x89, 0x8E, 0, 0, 0};
    static constexpr std::uint8_t RegisterVoiceSignature[] = {0x53, 0x8B, 0x59, 0x04, 0x85, 0xDB};
    static constexpr std::uint8_t UnregisterVoiceSignature[] = {0x51, 0x56, 0x8B, 0xF1, 0x8B, 0x46, 0x04};
    static constexpr std::uint8_t AnnounceStrategySignature[] = {0x83, 0xEC, 0x0C, 0x56, 0x8B, 0xF1, 0x8B, 0x06};
    static constexpr std::uint8_t ExecuteStrategySignature[] = {0xA1, 0xC8, 0x3C, 0x99, 0, 0x8B, 0x90, 0x84, 1, 0, 0};
    static constexpr std::uint8_t CanDescribeModelSignature[] = {0x64, 0xa1, 0, 0, 0, 0, 0x6a, 0xff};
    static constexpr std::uint8_t ReportLocationSignature[] = {0xA1, 0xC8, 0x3C, 0x99, 0x00, 0x83, 0xEC, 0x20};
    static constexpr std::uint8_t CanDescribeModelEligibilitySignature[] = {0x64, 0xA1, 0, 0, 0, 0, 0x6A, 0xFF};
    static constexpr std::uint8_t SetupFlowResetSignature[] = {0x56, 0x8B, 0xF1, 0x8B, 0x06};
    static constexpr std::uint8_t FlowSetStateSignature[] = {
        0x8B,
        0x41,
        0x04,
        0x8B,
        0x54,
        MW05::layout::AttributeCollectionSize,
        0x04
    };

    static constexpr std::size_t ExecuteStrategySlot = 43;
    static constexpr std::size_t AnnounceStrategySlot = 40;
    static constexpr std::size_t ReportLocationSlot = 35;

    static constexpr std::size_t DescriptionColor = 0;
    static constexpr std::size_t DescriptionFlags = 4;
    static constexpr std::size_t VoiceRegistryEntries = 4;
    static constexpr std::size_t EventDescriptor = 0;
    static constexpr std::size_t QueueBegin = 0;
    static constexpr std::size_t QueueEnd = 4;
    static constexpr std::size_t ModelAttributes = 0x170;

    static constexpr std::uintptr_t DescribeVehiclePaint = 0x7012E0u;
    static constexpr std::uintptr_t Allocate = 0x652AD0u;
    static constexpr std::uintptr_t NavigationHandle = 0x00403700u;
    static constexpr std::uintptr_t StreetSpeechId = 0x00766130u;
    static constexpr std::uintptr_t VoiceRegistry = 0x009922C8u;
    static constexpr std::uintptr_t RegisterVoice = 0x00712B70u;
    static constexpr std::uintptr_t UnregisterVoice = 0x0070C490u;
    static constexpr std::uintptr_t SpeechQueues = 0x00993398u;
    static constexpr std::uintptr_t PendingEvent = 0x0099225Cu;
    static constexpr std::uintptr_t SpeechRuntime = 0x00992230u;
    static constexpr std::uintptr_t AnnounceStrategy = 0x7187C0u;
    static constexpr std::uintptr_t ExecuteStrategy = 0x7189C0u;
    static constexpr std::uintptr_t CanDescribeModel = 0x7050D0u;
    static constexpr std::uintptr_t InitialBackupAlternate = 0x901C7Cu;
    static constexpr std::uintptr_t ReportLocation = 0x00718390u;
    static constexpr std::uintptr_t ArrestEvent = 0x901D94u;
    static constexpr std::uintptr_t LostVisualEvent = 0x00901E0Cu;
    static constexpr std::size_t PaintDescription = 0x230;
    static constexpr std::size_t Direction = 0x1A4;
    static constexpr std::size_t Position = 0x10C;
    static constexpr std::size_t Heading = 0x124;
    static constexpr std::size_t Street = 0x1A8;
    static constexpr std::size_t VoiceBegin = 0x6C;
    static constexpr std::size_t VoiceEnd = 0x70;
    static constexpr std::size_t SpeechEventExtent = 0x10;
    static constexpr std::size_t SpeechEventActor = 0x0C;
    static constexpr std::size_t SpeechQueuesExtent = 0x50;
    static constexpr std::size_t SpeechQueueStride = 0x14;
    static constexpr std::size_t RuntimeExtent = 0x8C;
    static constexpr std::size_t RuntimePlayingEvent = 0x88;
    static constexpr std::size_t NavigationExtent = 0x90;
    static constexpr std::size_t NavigationRoadNavSlot = 18;
    static constexpr std::size_t FirstInvalidStreet = 81;
};
} // namespace NFSMWSDK::MW05::abi
