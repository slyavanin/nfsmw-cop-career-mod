#pragma once
#include <cstdint>
#include <cstddef>

namespace NFSMWSDK::MW05::abi
{
struct PursuitCamera final
{
    static constexpr std::uint8_t TrackCopLookAtCallSignature[] = {0xE8, 0xB6, 0xFC, 0xFF, 0xFF};
    static constexpr std::uint8_t BeginImpactSignature[] = {0x83, 0xEC, 0x5C, 0x53, 0x55, 0x56, 0x57, 0x8B, 0xF9};
    static constexpr std::uint8_t GetScreenEffectsSignature[] = {0x6A, 0xFF, 0x68, 0x14, 0xE5, 0x87, 0x00};
    static constexpr std::uint8_t ScreenFlashSignature[] = {0xD9, 0x44, 0x24, 0x04, 0x8B, 0x89, 0xCC, 0x01, 0x00, 0x00};

    static constexpr std::uintptr_t BeginImpact = 0x00469EC0u;
    static constexpr std::uintptr_t CameraList = 0x00911300u;
    static constexpr std::uintptr_t CameraCount = 0x00911308u;
    static constexpr std::uintptr_t FindCopPosition = 0x00475170u;
    static constexpr std::uintptr_t GetScreenEffects = 0x006DFAF0u;
    static constexpr std::uintptr_t ScreenFlash = 0x0073DEF0u;
    static constexpr std::uintptr_t TrackCopLookAtCall = 0x004754B5u;
    static constexpr std::uintptr_t CinematicCount = 0x008EE348u;
    static constexpr std::uintptr_t Replay = 0x009885C8u;
    static constexpr std::uintptr_t CameraOverride = 0x00911055u;
    static constexpr std::size_t Extent = 0x2C4;
    static constexpr std::size_t ViewId = 8;
    static constexpr std::size_t ImpactTime = 0x2B4;
    static constexpr std::size_t TrackCopTime = 0x2B8;
    static constexpr std::size_t MaximumCameras = 16;
    static constexpr std::size_t PlayerViewId = 1;
};
} // namespace NFSMWSDK::MW05::abi
