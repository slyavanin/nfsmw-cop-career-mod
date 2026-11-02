#pragma once
#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct RaceHud final
{
    static constexpr char Package[] = "HUD_SingleRace.fng";
    static constexpr std::uint32_t Root = 0x5D0101F1u;
    static constexpr std::uint32_t Board = 0x5C7A5C8Au;
    static constexpr std::uint32_t Timing = 0xB1C5ED0Du;
    static constexpr std::uint32_t Standings = 0x5ED609A1u;
    static constexpr std::uint32_t PursuitRoot = 0xAB9C1D4Du;
    static constexpr std::uint32_t Milestones = 0x2269D232u;
};

struct RaceResults final
{
    static constexpr std::uint8_t RefreshSignature[] = {0x56, 0x8B, 0xF1, 0x8B, 0x86, 0xCC, 0x01, 0x00, 0x00};

    static constexpr char Package[] = "PostRace_Results.fng";
    static constexpr std::uintptr_t Refresh = 0x005A19C0u;
    static constexpr std::size_t ScreenExtent = 0x1E8;
    static constexpr std::size_t ScreenPackageName = 0x10;
    static constexpr std::size_t ScreenPage = 0x1E4;
    static constexpr int StandingsPage = 0;
    static constexpr std::uint32_t Title = 0x848122A4u;
    static constexpr std::uint32_t TitleShadow = 0xB7CD77E5u;
    static constexpr std::uint32_t PrimaryHeader = 0x586AB4A6u;
    static constexpr std::uint32_t SecondaryHeader = 0x44AC8987u;
    static constexpr std::uint32_t TimeHeader = 0x30EE5E68u;
    static constexpr std::uint32_t MetricRows[] = {0x57F17624u, 0xA4EBB2E5u, 0xF1E5EFA6u, 0x3EE02C67u};
    static constexpr unsigned SingleDigitRowCount = 9;
    static constexpr std::uint32_t PositionSingleDigit = 0x38B136A8u;
    static constexpr std::uint32_t PositionDoubleDigit = 0x4ED80BD8u;
    static constexpr std::uint32_t NameSingleDigit = 0x85AB7369u;
    static constexpr std::uint32_t NameDoubleDigit = 0x3B19E0B9u;
    static constexpr std::uint32_t TimeSingleDigit = 0xD2A5B02Au;
    static constexpr std::uint32_t TimeDoubleDigit = 0x275BB59Au;
    static constexpr float TitleWidth = 470.0f;
    static constexpr float TitleScale = 0.9f;
    static constexpr float HeaderWidth = 510.0f;
    static constexpr float LabelWidth = 370.0f;
    static constexpr float ValueWidth = 135.0f;
    static constexpr float TextScale = 0.8f;
};

struct MilestoneHud final
{
    static constexpr std::uint32_t Root = RaceHud::Milestones;
    static constexpr std::uint32_t Header = 0x5AB48C86u;
    static constexpr std::uint32_t Icons = 0x5AB1F0A3u;
    static constexpr std::uint32_t ProgressGroup = 0xF4405EC0u;
    static constexpr std::uint32_t ProgressBacking = 0x5C697702u;
    static constexpr std::uint32_t ShowRowsAnimation = 0x5079C8F8u;
    static constexpr std::uint32_t ShowProgressAnimation = 0x001CA7C0u;
    static constexpr std::uint32_t CompletedText = 0x894662C5u;
    static constexpr std::uint32_t ProgressText = 0xC3E48FBFu;
    static constexpr std::uint32_t FirstIcon = 0xD21AABC2u;
    static constexpr std::uint32_t FirstIconMarker = 0xA3811755u;
    static constexpr std::uint32_t CompletedColor = 0x3FFFFFFFu;
    static constexpr std::uint32_t ActiveColor = 0xFFFFFFFFu;
};
} // namespace NFSMWSDK::MW05::abi
