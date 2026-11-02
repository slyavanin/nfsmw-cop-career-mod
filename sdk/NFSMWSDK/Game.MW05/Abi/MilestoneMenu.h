#pragma once
#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct MilestoneMenu final
{
    static constexpr std::uint8_t NotifySignature[] = {0x64, 0xA1, 0, 0, 0, 0};
    static constexpr std::uint8_t BuildSignature[] = {0x53, 0x55, 0x56, 0x8B, 0xF1};
    static constexpr std::uint8_t MapRefreshSignature[] = {0x83, 0xEC, 0x14, 0x57, 0x8B, 0xF9};
    static constexpr std::uint8_t GridRefreshSignature[] = {0x83, 0xEC, 0x28, 0x53, 0x56};
    static constexpr std::uint8_t MilestoneHudTickSignature[] = {0x83, 0xEC, 0x28, 0x56, 0x8B, 0xF1};
    static constexpr std::uint8_t OverviewSignature[] = {0x83, 0xEC, 0x30, 0xA1, 0x3C, 0xCA, 0x91, 0x00};
    static constexpr std::uint8_t FindBinSignature[] = {0x53, 0x55, 0x56, 0x8B, 0xF1};
    static constexpr std::uint8_t RaceWinsSignature[] = {0x0F, 0xB7, 0x41, 0x1A, 0xC3};
    static constexpr std::uint8_t RequiredRaceWinsSignature[] = {0x6A, 0x00, 0x68, 0xDC, 0xFE, 0x17, 0xD6};
    static constexpr std::uint8_t ConstructOptionSignature[] = {0x8B, 0x54, 0x24, 0x08, 0x8B, 0xC1};
    static constexpr std::uint8_t AddOptionSignature[] = {0x57, 0x8B, 0x7C, 0x24, 0x08, 0x85, 0xFF};
    static constexpr std::uint8_t SendPackageMessageSignature[] = {
        0x8B,
        0x44,
        0x24,
        0x08,
        0x85,
        0xC0,
        0x57,
        0x8B,
        0xF9
    };
    static constexpr std::uint8_t EventMapLocationSignature[] = {0x6A, 0xFF, 0x68, 0x28, 0x51, 0x87, 0x00};
    static constexpr std::uint8_t SetupMapSignature[] = {0x8B, 0x44, 0x24, 0x10, 0x56, 0x8B, 0xF1};
    static constexpr std::uint8_t UpdateMapSignature[] = {0xA1, 0xBC, 0x59, 0x92, 0x00, 0x56};
    static constexpr std::uint8_t SetMapDestinationSignature[] = {0x8B, 0x44, 0x24, 0x04, 0xD9, 0x40, 0x04};
    static constexpr std::uint8_t SetDistrictTextSignature[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0};
    static constexpr std::uint8_t AnimateSignature[] = {0x8B, 0x44, 0x24, 0x04, 0x85, 0xC0};
    static constexpr std::uint8_t FirstMilestoneSignature[] = {0x8B, 0x44, 0x24, 0x08, 0x8B, 0x54, 0x24, 0x04};
    static constexpr std::uint8_t MilestoneEventSignature[] = {0x6A, 0xFF, 0x68, 0x38, 0x52, 0x87, 0x00};
    static constexpr std::uint8_t AllocateEventSignature[] = {
        0x8B,
        0x54,
        0x24,
        0x04,
        0x8B,
        0x0D,
        0x90,
        0x03,
        0x92,
        0x00
    };
    static constexpr std::uint8_t LeaveSafehouseSignature[] = {0x83, 0x3D, 0x90, 0x5E, 0x92, 0x00, 0x03};
    static constexpr std::uint8_t ConstructResumeEventSignature[] = {
        0x8B,
        0xC1,
        0xC7,
        0x40,
        0x04,
        0x10,
        0x00,
        0x00,
        0x00
    };
    static constexpr std::uint8_t BountyEventSignature[] = {0x8B, 0x44, 0x24, 0x04, 0x3B, 0x81, 0xB4, 0x00, 0x00, 0x00};

    static constexpr std::size_t Map = 0xE4u;
    static constexpr std::size_t MapResource = 0xE8u;
    static constexpr std::size_t MapState = 0xCCu;
    static constexpr std::size_t MapZoom = 0x1Cu;
    static constexpr std::size_t MapPosition = 0x74u;
    static constexpr std::size_t SecondAxis = 0x2Cu;
    static constexpr std::size_t AxisCurrentVelocity = 4u;
    static constexpr std::size_t AxisTarget = 8u;
    static constexpr std::size_t AxisTargetVelocity = 12u;
    static constexpr std::size_t AxisState = 0x28u;

    static constexpr std::uintptr_t Notify = 0x00551F80u;
    static constexpr std::uintptr_t Build = 0x00552440u;
    static constexpr std::uintptr_t MapRefresh = 0x005481C0u;
    static constexpr std::uintptr_t GridRefresh = 0x0052FB70u;
    static constexpr std::size_t GridOffset = 0x2Cu;
    static constexpr std::size_t Selected = 0x44u;
    static constexpr std::size_t Package = 0x10u;
    static constexpr std::uint32_t Confirm = 0xC3960EB9u;
    static constexpr std::uint32_t Launch = 0xD05FC3A3u;
    static constexpr std::uint32_t InGameArrestIcon = 0x37597C4Eu;
    static constexpr std::uint32_t SafehouseArrestIcon = 0x28D4FE33u;
    static constexpr std::uint32_t QuickArrestIcon = 0x831B7EBEu;
    static constexpr std::uint32_t HeatIcon = 0xC30EA0A9u;
    static constexpr std::uintptr_t MilestoneHudTick = 0x0059F7C0u;
    static constexpr std::uintptr_t Overview = 0x0052EE50u;
    static constexpr std::uintptr_t Career = 0x0091E00Cu;
    static constexpr std::uintptr_t BountyEvent = 0x005DDB00u;
    static constexpr std::uintptr_t OpponentBin = 0x0091CA3Cu;
    static constexpr std::uintptr_t CareerRecords = 0x0091E004u;
    static constexpr std::uintptr_t FindBin = 0x005E3980u;
    static constexpr std::uintptr_t RaceWins = 0x005DD1D0u;
    static constexpr std::uintptr_t RequiredRaceWins = 0x005DD1A0u;
    static constexpr std::uintptr_t SendPackageMessage = 0x00516BE0u;
    static constexpr std::uintptr_t GridOption = 0x00588250u;
    static constexpr std::uintptr_t MilestoneEvent = 0x005E5640u;
    static constexpr std::uintptr_t EventMapLocation = 0x005E44D0u;
    static constexpr std::uintptr_t SetupMap = 0x00546400u;
    static constexpr std::uintptr_t SetMapDestination = 0x00651550u;
    static constexpr std::uintptr_t SetDistrictText = 0x00514E20u;
    static constexpr std::uintptr_t RefreshGrid = 0x00593910u;
    static constexpr std::uintptr_t SetTexture = 0x00527EE0u;
    static constexpr std::uintptr_t ClearGrid = 0x00593880u;
    static constexpr std::uintptr_t AllocateOption = 0x00652AD0u;
    static constexpr std::uintptr_t ConstructOption = 0x005881C0u;
    static constexpr std::uintptr_t AddOption = 0x0059BD30u;
    static constexpr std::uintptr_t SelectOption = 0x00593560u;
    static constexpr std::uintptr_t BaseNotify = 0x005A58B0u;
    static constexpr std::uintptr_t UpdateMap = 0x00510C70u;
    static constexpr std::uintptr_t Animate = 0x00524920u;
    static constexpr std::uintptr_t RelocateToEvent = 0x005EBC80u;
    static constexpr std::uintptr_t AllocateEvent = 0x00627400u;
    static constexpr std::uintptr_t ConstructResumeEvent = 0x006242F0u;
    static constexpr std::uintptr_t LeaveSafehouse = 0x0056C5B0u;
    static constexpr std::uintptr_t FirstMilestone = 0x005E46D0u;
    static constexpr std::uintptr_t BountyNotify = 0x00552570u;
    static constexpr std::uint32_t Accept = 0x0C407210u;
    static constexpr std::uint32_t ChallengeGroup = 0x55F6AA1Au;
    static constexpr std::uint32_t DistrictLabel = 0xAF51DD73u;
    static constexpr std::uint32_t Title = 0xB5117FDEu;
    static constexpr std::uint32_t TitleShadow = 0xCFA23A2Du;
    static constexpr std::uint32_t Description = 0x028049D6u;
    static constexpr std::uint32_t RewardLabel = 0xB8B17C4Cu;
    static constexpr std::uint32_t Status = 0xB21D69BDu;
    static constexpr std::uint32_t Progress = 0xF91A59F6u;
    static constexpr std::uint32_t SecondaryStatus = 0xB514E2D8u;
    static constexpr std::uint32_t CompletedCount = 0x5A856A34u;
    static constexpr std::uint32_t RequiredCount = 0x2D4D22C8u;
    static constexpr std::uint32_t CompletedIcon = 0x028FEADDu;
    static constexpr std::uint32_t SelectedIcon = 0xF97EC5D5u;
    static constexpr std::uint32_t UpdateMessage = 0xC98356BAu;
    static constexpr std::uint32_t MilestoneCheck = 0x4C3B1537u;
    static constexpr std::uint32_t ExperienceCheck = 0x4C3B1538u;
    static constexpr std::uint32_t CheckComplete = 0xE6361F46u;
    static constexpr std::uint32_t CheckIncomplete = 0x0016A259u;
    static constexpr std::size_t ScreenExtent = 0xECu;
    static constexpr std::size_t BountyScreenExtent = 0x170u;
    static constexpr std::size_t OptionExtent = 0x1Cu;
    static constexpr std::size_t OptionLocked = 0x16u;
    static constexpr std::size_t OptionEventIndex = 0x18u;
    static constexpr std::size_t CareerExtent = 0x2BCu;
    static constexpr std::size_t RecordsExtent = 0x28u;
    static constexpr std::size_t BinExtent = 0x1Cu;
    static constexpr std::size_t OverviewExtent = 0x14Bu;
    static constexpr std::size_t OverviewEligible = 0x149u;
    static constexpr std::size_t OverviewPending = 0x14Au;
    static constexpr std::size_t MilestoneCount = 0xA4u;
    static constexpr std::size_t MilestoneRecords = 0xA8u;
    static constexpr std::size_t MilestoneSize = 0x14u;
    static constexpr std::size_t MilestoneBin = 0xAu;
    static constexpr std::size_t OptionSize = 0x18u;
    static constexpr std::size_t TitleObject = 0x54u;
    static constexpr std::size_t LaunchEvent = 0x11Cu;
    static constexpr std::size_t LaunchFromSafehouse = 0x111u;
    static constexpr std::size_t LaunchRace = 0x114u;
};

struct MilestoneOverview final
{
    static constexpr std::uint32_t Title = 0x0A4E0084u;
    static constexpr std::uint32_t Completed = 0xD802FBA8u;
    static constexpr std::uint32_t Required = 0x7242962Eu;
    static constexpr std::uint32_t CurrentExperience = 0x322B18F9u;
    static constexpr std::uint32_t RequiredExperience = 0x055C6E5Fu;
    static constexpr std::uint32_t Header = 0xEB406FECu;
    static constexpr std::uint32_t InGameHeader = 0xF91A59F6u;
    static constexpr std::uint32_t ExperienceLabels[] = {0x8EF2B615u, 0x8EF2B617u, 0x323A23D7u};
};
} // namespace NFSMWSDK::MW05::abi
