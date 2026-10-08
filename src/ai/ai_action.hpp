#pragma once

namespace cpa::nfs
{
// Actions are selected by the native goal; this catalog does not expose SetAction.
enum class AIAction
{
    None,
    Traffic,
    Race,
    PursuitOffRoad,
    TooDamaged,
    GetUnstuck,
    Airborne,
    StopShort,
    Ram,
    HeadOnRam,
    StaticRoadBlock,
    Spline,
    Strafe,
    JackKnife,
    HeliPursuit,
    HeliExit,
};
} // namespace cpa::nfs
