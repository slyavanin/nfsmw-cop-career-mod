#include "player/player_pursuit_ai.hpp"

namespace cpa
{
void PlayerPursuitAiAdapter::PrepareJoin(
    native::AITarget* target, native::ISimable* simable, native::IVehicle* vehicle)
{
    StartPatrol();
    pursuitTarget = target;
    targetSimable = simable;
    targetVehicle = vehicle;
}

void PlayerPursuitAiAdapter::StartPatrol()
{
    retainNativePursuit = false;
    nativePursuitEndDeferred = false;
    nativePursuitEndDeferredLogged = false;
    inPursuit = false;
    canSeeTarget = false;
    withinEngagementRadius = false;
    requestReturnedLogged = false;
    startPursuitLogged = false;
    setInPursuitLogged = false;
}

void PlayerPursuitAiAdapter::StartPursuit(native::AITarget* target)
{
    if (target)
    {
        pursuitTarget = target;
    }
    nativePursuitEndDeferred = false;
    nativePursuitEndDeferredLogged = false;
    inPursuit = true;
    withinEngagementRadius = false;
    targetSeenAt = GetTickCount();
}

void PlayerPursuitAiAdapter::EndPursuit()
{
    retainNativePursuit = false;
    nativePursuitEndDeferred = false;
    nativePursuitEndDeferredLogged = false;
    inPursuit = false;
    inFormation = false;
    inPosition = false;
    canSeeTarget = false;
    withinEngagementRadius = false;
}

void PlayerPursuitAiAdapter::SetNativePursuitRetention(bool enabled)
{
    retainNativePursuit = enabled;
}

bool PlayerPursuitAiAdapter::DeferNativePursuitEnd()
{
    if (!retainNativePursuit)
    {
        return false;
    }
    nativePursuitEndDeferred = true;
    if (!nativePursuitEndDeferredLogged)
    {
        Log("deferred transient native IPursuitAI end for active police-player pursuit");
        nativePursuitEndDeferredLogged = true;
    }
    return true;
}

bool PlayerPursuitAiAdapter::NativePursuitEndDeferred() const
{
    return nativePursuitEndDeferred;
}

void PlayerPursuitAiAdapter::ClearDeferredNativePursuitEnd()
{
    nativePursuitEndDeferred = false;
    nativePursuitEndDeferredLogged = false;
}

void PlayerPursuitAiAdapter::Log(const char* message) const
{
    if (logSink)
    {
        logSink(message);
    }
}
} // namespace cpa
