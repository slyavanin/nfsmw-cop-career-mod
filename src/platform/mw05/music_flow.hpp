#pragma once
#include <cstdint>

namespace game::mw05
{
struct MusicFlow final
{
    static constexpr std::uintptr_t MusicFlowHeapScanBegin = 0x01000000u;
    static constexpr std::uintptr_t MusicFlowHeapScanEnd = 0x10000000u;
    static constexpr std::uint32_t DefaultPursuitMusicEvent = 0x016E7282u;
};
} // namespace game::mw05
