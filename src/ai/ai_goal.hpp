#pragma once

namespace cpa::nfs
{
// Known native names, not native hash values or a list of assignable commands.
enum class AIGoal
{
    None,
    Patrol,
    Pursuit,
    Racer,
    Traffic,
    FleePursuit,
    PullOver,
    StaticRoadBlock,
    Ram,
    HeadOnRam,
    Pit,
    StopShort,
    HeliPursuit,
    HeliRoadBlock,
    HeliExit,
};
} // namespace cpa::nfs
