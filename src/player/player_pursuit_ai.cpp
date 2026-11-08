#include "platform/sdk.hpp"
#include "player/player_pursuit_ai.hpp"
#include "platform/logger.hpp"

namespace cpa
{
void PlayerPursuitAiAdapter::PrepareJoin(
    native::AITarget* target, const CVehicle& vehicle)
{
    StartPatrol();
    pursuitTarget = target;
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
        NFSLog("deferred transient native IPursuitAI end for active police-player pursuit");
        nativePursuitEndDeferredLogged = true;
    }
    return true;
}

bool PlayerPursuitAiAdapter::IsNativePursuitEndDeferred() const
{
    return nativePursuitEndDeferred;
}

void PlayerPursuitAiAdapter::ClearDeferredNativePursuitEnd()
{
    nativePursuitEndDeferred = false;
    nativePursuitEndDeferredLogged = false;
}

void PlayerPursuitAiAdapter::NFSLog(const char* message) const
{
    if (logSink)
    {
        logSink(message);
    }
}
} // namespace cpa
