#pragma once

#include <cstdint>

namespace cpa::nfs
{
// Native FormationType values consumed by SoundAI::StrategyFlow.
enum class PursuitFormation : int
{
    None = 0,
    Pit = 1,
    Box = 2,
    RollingBlock = 3,
    Follow = 4,
    Helicopter = 5,
    Herd = 6,
    StaggerFollow = 7, };

enum class PursuitStatus : int
{
    Unknown = -1,
    InitialChase = 0,
    BackupRequested = 1,
    Cooldown = 2,
    Busted = 3,
    Evaded = 4, };
} // namespace cpa::nfs
