#include "core/numeric_constants.hpp"
#include "platform/logger.hpp"
#include "player/player_pursuit_ai.hpp"

#include <array>

#include "platform/calling_conventions.hpp"

namespace cpa
{
namespace
{
// Keeps the game's raw IPursuitAI ABI isolated from the stateful adapter.
// Every entry below is a native calling-convention thunk; gameplay state
// remains owned by PlayerPursuitAiAdapter.
class PlayerPursuitAiNativeApi final
{
public:
    static std::array<void*, static_cast<std::size_t>(nfs::mw05::IPursuitAISlot::Count)>& Vtable();

private:
    static void* CPA_THISCALL Destroy(PlayerPursuitAiAdapter* self, unsigned)
    {
        return self;
    }

    static void CPA_THISCALL StartPatrol(PlayerPursuitAiAdapter* self)
    {
        if (self->DeferNativePursuitEnd())
        {
            return;
        }
        if (self->inPursuit)
        {
            self->NFSLog("native IPursuitAI returned police player to patrol");
        }
        self->StartPatrol();
    }

    static void CPA_THISCALL StartRoadBlock(PlayerPursuitAiAdapter*)
    {
    }

    static void CPA_THISCALL StartFlee(PlayerPursuitAiAdapter*)
    {
    }

    static void CPA_THISCALL DoInPositionGoal(PlayerPursuitAiAdapter*)
    {
    }

    static void CPA_THISCALL SetInPursuit(PlayerPursuitAiAdapter* self, bool value)
    {
        if (!value && self->DeferNativePursuitEnd())
        {
            return;
        }
        if (self->inPursuit != value)
        {
            self->NFSLog(
                value
                    ? "native IPursuitAI enabled police-player pursuit state"
                    : "native IPursuitAI disabled police-player pursuit state"
            );
        }
        self->inPursuit = value;
        if (value && !self->setInPursuitLogged)
        {
            self->NFSLog("native AIPursuit set police player in-pursuit state");
            self->setInPursuitLogged = true;
        }
    }

    static bool CPA_THISCALL GetInPursuit(PlayerPursuitAiAdapter* self)
    {
        return self->inPursuit;
    }

    static void CPA_THISCALL StartPursuit(PlayerPursuitAiAdapter* self, native::AITarget* target, native::ISimable*)
    {
        self->StartPursuit(target);
        if (!self->startPursuitLogged)
        {
            self->NFSLog("native AIPursuit started pursuit for police player");
            self->startPursuitLogged = true;
        }
    }

    static void CPA_THISCALL EndPursuit(PlayerPursuitAiAdapter* self)
    {
        if (self->DeferNativePursuitEnd())
        {
            return;
        }
        self->NFSLog("native IPursuitAI ended police-player pursuit");
        self->EndPursuit();
    }

    static native::AITarget* CPA_THISCALL GetPursuitTarget(PlayerPursuitAiAdapter* self)
    {
        if (self->pursuitTarget && !self->requestReturnedLogged)
        {
            self->NFSLog("player IPursuitAI returned a native pursuit target");
            self->requestReturnedLogged = true;
        }
        return self->pursuitTarget;
    }

    static native::AITarget* CPA_THISCALL OnPursuitRequest(PlayerPursuitAiAdapter* self)
    {
        return GetPursuitTarget(self);
    }

    static bool CPA_THISCALL StartSupportGoal(PlayerPursuitAiAdapter*)
    {
        return false;
    }

    static void CPA_THISCALL SetInFormation(PlayerPursuitAiAdapter* self, bool value)
    {
        self->inFormation = value;
    }

    static bool CPA_THISCALL GetInFormation(PlayerPursuitAiAdapter* self)
    {
        return self->inFormation;
    }

    static void CPA_THISCALL SetInPosition(PlayerPursuitAiAdapter* self, bool value)
    {
        self->inPosition = value;
    }

    static bool CPA_THISCALL GetInPosition(PlayerPursuitAiAdapter* self)
    {
        return self->inPosition;
    }

    static void CPA_THISCALL SetPursuitOffset(PlayerPursuitAiAdapter* self, const Vector3& value)
    {
        self->pursuitOffset = value;
    }

    static const Vector3* CPA_THISCALL GetPursuitOffset(PlayerPursuitAiAdapter* self)
    {
        return &self->pursuitOffset;
    }

    static void CPA_THISCALL SetInPositionGoal(PlayerPursuitAiAdapter* self, const std::uint32_t& value)
    {
        self->inPositionGoal = value;
    }

    static const std::uint32_t* CPA_THISCALL GetInPositionGoal(PlayerPursuitAiAdapter* self)
    {
        return &self->inPositionGoal;
    }

    static void CPA_THISCALL SetInPositionOffset(PlayerPursuitAiAdapter* self, const Vector3& value)
    {
        self->inPositionOffset = value;
    }

    static const Vector3* CPA_THISCALL GetInPositionOffset(PlayerPursuitAiAdapter* self)
    {
        return &self->inPositionOffset;
    }

    static void CPA_THISCALL SetBreaker(PlayerPursuitAiAdapter* self, bool value)
    {
        self->breaker = value;
    }

    static bool CPA_THISCALL GetBreaker(PlayerPursuitAiAdapter* self)
    {
        return self->breaker;
    }

    static void CPA_THISCALL SetChicken(PlayerPursuitAiAdapter* self, bool value)
    {
        self->chicken = value;
    }

    static bool CPA_THISCALL GetChicken(PlayerPursuitAiAdapter* self)
    {
        return self->chicken;
    }

    static void CPA_THISCALL SetDamagedByPerp(PlayerPursuitAiAdapter* self, bool value)
    {
        self->damagedByPerp = value;
    }

    static bool CPA_THISCALL GetDamagedByPerp(PlayerPursuitAiAdapter* self)
    {
        return self->damagedByPerp;
    }

    static int CPA_THISCALL GetSirenState(PlayerPursuitAiAdapter* self)
    {
        return self->inPursuit ? 1 : 0;
    }

    static float CPA_THISCALL GetTimeSinceTargetSeen(PlayerPursuitAiAdapter* self)
    {
        return self->targetSeenAt
                   ? static_cast<float>(GetTickCount() - self->targetSeenAt) * numeric::SecondsPerMillisecond
                   : 0.0f;
    }

    static void CPA_THISCALL ZeroTimeSinceTargetSeen(PlayerPursuitAiAdapter* self)
    {
        self->targetSeenAt = GetTickCount();
    }

    static bool CPA_THISCALL CanSeeTarget(PlayerPursuitAiAdapter* self, void*)
    {
        return self->canSeeTarget;
    }

    static const std::uint32_t* CPA_THISCALL GetSupportGoal(PlayerPursuitAiAdapter* self)
    {
        return &self->supportGoal;
    }

    static void CPA_THISCALL SetSupportGoal(PlayerPursuitAiAdapter* self, std::uint32_t value)
    {
        self->supportGoal = value;
    }

    static void CPA_THISCALL SetWithinEngagementRadius(PlayerPursuitAiAdapter* self)
    {
        // This latch belongs to the police participant, not to the local-player
        // offender state. Once PlayerCar's pursuit target is an AI racer it is
        // safe, and necessary, to preserve the value supplied by AIPursuit.
        self->withinEngagementRadius = true;
    }

    static bool CPA_THISCALL WasWithinEngagementRadius(PlayerPursuitAiAdapter* self)
    {
        return self->withinEngagementRadius;
    }

    static constexpr std::size_t kPursuitAiSlotCount = static_cast<std::size_t>(nfs::mw05::IPursuitAISlot::Count);

    static std::array<void*, kPursuitAiSlotCount>& BuildVtable()
    {
        static std::array<void*, kPursuitAiSlotCount> table = []
        {
            using Slot = nfs::mw05::IPursuitAISlot;
            std::array<void*, kPursuitAiSlotCount> entries{};
            entries[static_cast<std::size_t>(Slot::Destructor)] = reinterpret_cast<void*>(&Destroy);
            entries[static_cast<std::size_t>(Slot::StartPatrol)] = reinterpret_cast<void*>(&StartPatrol);
            entries[static_cast<std::size_t>(Slot::StartRoadBlock)] = reinterpret_cast<void*>(&StartRoadBlock);
            entries[static_cast<std::size_t>(Slot::StartFlee)] = reinterpret_cast<void*>(&StartFlee);
            entries[static_cast<std::size_t>(Slot::SetInPursuit)] = reinterpret_cast<void*>(&SetInPursuit);
            entries[static_cast<std::size_t>(Slot::GetInPursuit)] = reinterpret_cast<void*>(&GetInPursuit);
            entries[static_cast<std::size_t>(Slot::StartPursuit)] = reinterpret_cast<void*>(&StartPursuit);
            entries[static_cast<std::size_t>(Slot::DoInPositionGoal)] = reinterpret_cast<void*>(&DoInPositionGoal);
            entries[static_cast<std::size_t>(Slot::EndPursuit)] = reinterpret_cast<void*>(&EndPursuit);
            entries[static_cast<std::size_t>(Slot::GetPursuitTarget)] = reinterpret_cast<void*>(&GetPursuitTarget);
            entries[static_cast<std::size_t>(Slot::StartSupportGoal)] = reinterpret_cast<void*>(&StartSupportGoal);
            entries[static_cast<std::size_t>(Slot::PursuitRequest)] = reinterpret_cast<void*>(&OnPursuitRequest);
            entries[static_cast<std::size_t>(Slot::SetInFormation)] = reinterpret_cast<void*>(&SetInFormation);
            entries[static_cast<std::size_t>(Slot::GetInFormation)] = reinterpret_cast<void*>(&GetInFormation);
            entries[static_cast<std::size_t>(Slot::SetInPosition)] = reinterpret_cast<void*>(&SetInPosition);
            entries[static_cast<std::size_t>(Slot::GetInPosition)] = reinterpret_cast<void*>(&GetInPosition);
            entries[static_cast<std::size_t>(Slot::SetPursuitOffset)] = reinterpret_cast<void*>(&SetPursuitOffset);
            entries[static_cast<std::size_t>(Slot::GetPursuitOffset)] = reinterpret_cast<void*>(&GetPursuitOffset);
            entries[static_cast<std::size_t>(Slot::SetInPositionGoal)] = reinterpret_cast<void*>(&SetInPositionGoal);
            entries[static_cast<std::size_t>(Slot::GetInPositionGoal)] = reinterpret_cast<void*>(&GetInPositionGoal);
            entries[static_cast<std::size_t>(Slot::SetInPositionOffset)] = reinterpret_cast<void*>(&
                SetInPositionOffset);
            entries[static_cast<std::size_t>(Slot::GetInPositionOffset)] = reinterpret_cast<void*>(&
                GetInPositionOffset);
            entries[static_cast<std::size_t>(Slot::SetBreaker)] = reinterpret_cast<void*>(&SetBreaker);
            entries[static_cast<std::size_t>(Slot::GetBreaker)] = reinterpret_cast<void*>(&GetBreaker);
            entries[static_cast<std::size_t>(Slot::SetChicken)] = reinterpret_cast<void*>(&SetChicken);
            entries[static_cast<std::size_t>(Slot::GetChicken)] = reinterpret_cast<void*>(&GetChicken);
            entries[static_cast<std::size_t>(Slot::SetDamagedByPerp)] = reinterpret_cast<void*>(&SetDamagedByPerp);
            entries[static_cast<std::size_t>(Slot::GetDamagedByPerp)] = reinterpret_cast<void*>(&GetDamagedByPerp);
            entries[static_cast<std::size_t>(Slot::GetSirenState)] = reinterpret_cast<void*>(&GetSirenState);
            entries[static_cast<std::size_t>(Slot::GetTimeSinceTargetSeen)] = reinterpret_cast<void*>(&
                GetTimeSinceTargetSeen);
            entries[static_cast<std::size_t>(Slot::ZeroTimeSinceTargetSeen)] = reinterpret_cast<void*>(&
                ZeroTimeSinceTargetSeen);
            entries[static_cast<std::size_t>(Slot::CanSeeTarget)] = reinterpret_cast<void*>(&CanSeeTarget);
            entries[static_cast<std::size_t>(Slot::GetSupportGoal)] = reinterpret_cast<void*>(&GetSupportGoal);
            entries[static_cast<std::size_t>(Slot::SetSupportGoal)] = reinterpret_cast<void*>(&SetSupportGoal);
            entries[static_cast<std::size_t>(Slot::SetWithinEngagementRadius)] = reinterpret_cast<void*>(&
                SetWithinEngagementRadius);
            entries[static_cast<std::size_t>(Slot::WasWithinEngagementRadius)] = reinterpret_cast<void*>(&
                WasWithinEngagementRadius);
            return entries;
        }();
        return table;
    }
};

std::array<void*, static_cast<std::size_t>(nfs::mw05::IPursuitAISlot::Count)>& PlayerPursuitAiNativeApi::Vtable()
{
    return BuildVtable();
}
} // namespace

PlayerPursuitAiAdapter::PlayerPursuitAiAdapter(LogSink logSink) :
    vtable(PlayerPursuitAiNativeApi::Vtable().data()),
    logSink(logSink)
{
}
} // namespace cpa
