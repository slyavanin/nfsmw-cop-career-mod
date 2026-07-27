#pragma once

#include <cstdint>

namespace cpa::profile {

inline constexpr char kBuildId[] =
    "build 2026-07-27 native-police-radio-v38";

inline constexpr std::uint8_t kExpectedSetCopGoalPrologue[] = {
    0x53, 0x8B, 0xD9, 0x8B, 0x83, 0xF4, 0xF8, 0xFF, 0xFF};
inline constexpr std::uint8_t kExpectedInitializeCarSfxPrologue[] = {
    0x8B, 0x44, 0x24, 0x04, 0x56, 0x8B, 0xF1};
inline constexpr std::uint8_t kExpectedBuildAudioSnapshotCall[] = {
    0xE8, 0xCC, 0x87, 0x23, 0x00};
inline constexpr std::uint8_t kExpectedSetSoundControlFlagPrologue[] = {
    0xA0, 0xBC, 0xE5, 0x8E, 0x00};
inline constexpr std::uint8_t kExpectedScriptSpawnCopPrologue[] = {
    0x83, 0xEC, 0x18, 0x57, 0x8B, 0x7C, 0x24, 0x20};
inline constexpr std::uint8_t kExpectedFindInterfacePrologue[] = {
    0x83, 0xEC, 0x08, 0x56, 0x8B, 0x71, 0x08};
inline constexpr std::uint8_t kExpectedCopManagerUpdatePrologue[] = {
    0x6A, 0xFF, 0x68, 0x28, 0x95, 0x86, 0x00};
inline constexpr std::uint8_t
    kExpectedCopManagerAddVehicleCallsite[] = {
        0x8B, 0x06, 0x51, 0x8B, 0xCE};
inline constexpr std::uint8_t kExpectedSoundAiSyncPursuitCall[] = {
    0xE8, 0xE4, 0x45, 0xFE, 0xFF};
inline constexpr std::uint8_t kExpectedSoundAiAddNewCopPrologue[] = {
    0x6A, 0xFF, 0x68, 0x9B, 0x03, 0x88, 0x00};
inline constexpr std::uint8_t kExpectedSoundAiRemoveCopPrologue[] = {
    0x57, 0x8B, 0xF9, 0x8B, 0x57, 0x5C};

}  // namespace cpa::profile
