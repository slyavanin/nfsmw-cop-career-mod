#include "pursuit/player_pursuit_ai.hpp"

#include <array>

#include "core/calling_conventions.hpp"

namespace cpa {
namespace {

// Keeps the game's raw IPursuitAI ABI isolated from the stateful adapter.
// Every entry below is a native calling-convention thunk; gameplay state
// remains owned by PlayerPursuitAiAdapter.
class PlayerPursuitAiNativeApi final {
public:
    static std::array<void*, static_cast<std::size_t>(
        PursuitAiSlot::Count)>& Vtable();

private:
    static void* CPA_THISCALL Destroy(
        PlayerPursuitAiAdapter* self, unsigned) {
        return self;
    }

    static void CPA_THISCALL StartPatrol(PlayerPursuitAiAdapter* self) {
        if (self->racePursuitLocked) {
            if (!self->raceEndSuppressedLogged) {
                self->Log(
                    "ignored native patrol transition while police race "
                    "target remains unfinished");
                self->raceEndSuppressedLogged = true;
            }
            return;
        }
        if (self->inPursuit) {
            self->Log("native IPursuitAI returned police player to patrol");
        }
        self->StartPatrol();
    }

    static void CPA_THISCALL NoOp(PlayerPursuitAiAdapter*) {}

    static void CPA_THISCALL SetInPursuit(
        PlayerPursuitAiAdapter* self, bool value) {
        if (!value &&
            self->racePursuitLocked) {
            if (!self->raceEndSuppressedLogged) {
                self->Log(
                    "ignored native pursuit disable while police race "
                    "target remains unfinished");
                self->raceEndSuppressedLogged = true;
            }
            return;
        }
        if (self->inPursuit != value) {
            self->Log(
                value
                    ? "native IPursuitAI enabled police-player pursuit state"
                    : "native IPursuitAI disabled police-player pursuit state");
        }
        self->inPursuit = value;
        if (value && !self->setInPursuitLogged) {
            self->Log(
                "native AIPursuit set police player in-pursuit state");
            self->setInPursuitLogged = true;
        }
    }

    static bool CPA_THISCALL GetInPursuit(PlayerPursuitAiAdapter* self) {
        return self->inPursuit;
    }

    static void CPA_THISCALL StartPursuit(
        PlayerPursuitAiAdapter* self, void* target, void*) {
        self->StartPursuit(target);
        if (!self->startPursuitLogged) {
            self->Log(
                "native AIPursuit started pursuit for police player");
            self->startPursuitLogged = true;
        }
    }

    static void CPA_THISCALL EndPursuit(PlayerPursuitAiAdapter* self) {
        if (self->racePursuitLocked) {
            if (!self->raceEndSuppressedLogged) {
                self->Log(
                    "ignored native pursuit end while police race "
                    "target remains unfinished");
                self->raceEndSuppressedLogged = true;
            }
            return;
        }
        self->Log("native IPursuitAI ended police-player pursuit");
        self->EndPursuit();
    }

    static void* CPA_THISCALL GetTarget(PlayerPursuitAiAdapter* self) {
        if (self->pursuitTarget && !self->requestReturnedLogged) {
            self->Log("player IPursuitAI returned a native pursuit target");
            self->requestReturnedLogged = true;
        }
        return self->pursuitTarget;
    }

    static bool CPA_THISCALL False(PlayerPursuitAiAdapter*) {
        return false;
    }

    static void CPA_THISCALL SetInFormation(
        PlayerPursuitAiAdapter* self, bool value) {
        self->inFormation = value;
    }

    static bool CPA_THISCALL GetInFormation(PlayerPursuitAiAdapter* self) {
        return self->inFormation;
    }

    static void CPA_THISCALL SetInPosition(
        PlayerPursuitAiAdapter* self, bool value) {
        self->inPosition = value;
    }

    static bool CPA_THISCALL GetInPosition(PlayerPursuitAiAdapter* self) {
        return self->inPosition;
    }

    static void CPA_THISCALL SetPursuitOffset(
        PlayerPursuitAiAdapter* self, const Vector3& value) {
        self->pursuitOffset = value;
    }

    static const Vector3* CPA_THISCALL GetPursuitOffset(
        PlayerPursuitAiAdapter* self) {
        return &self->pursuitOffset;
    }

    static void CPA_THISCALL SetInPositionGoal(
        PlayerPursuitAiAdapter* self, const std::uint32_t& value) {
        self->inPositionGoal = value;
    }

    static const std::uint32_t* CPA_THISCALL GetInPositionGoal(
        PlayerPursuitAiAdapter* self) {
        return &self->inPositionGoal;
    }

    static void CPA_THISCALL SetInPositionOffset(
        PlayerPursuitAiAdapter* self, const Vector3& value) {
        self->inPositionOffset = value;
    }

    static const Vector3* CPA_THISCALL GetInPositionOffset(
        PlayerPursuitAiAdapter* self) {
        return &self->inPositionOffset;
    }

    static void CPA_THISCALL SetBreaker(
        PlayerPursuitAiAdapter* self, bool value) {
        self->breaker = value;
    }

    static bool CPA_THISCALL GetBreaker(PlayerPursuitAiAdapter* self) {
        return self->breaker;
    }

    static void CPA_THISCALL SetChicken(
        PlayerPursuitAiAdapter* self, bool value) {
        self->chicken = value;
    }

    static bool CPA_THISCALL GetChicken(PlayerPursuitAiAdapter* self) {
        return self->chicken;
    }

    static void CPA_THISCALL SetDamagedByPerp(
        PlayerPursuitAiAdapter* self, bool value) {
        self->damagedByPerp = value;
    }

    static bool CPA_THISCALL GetDamagedByPerp(
        PlayerPursuitAiAdapter* self) {
        return self->damagedByPerp;
    }

    static int CPA_THISCALL GetSirenState(PlayerPursuitAiAdapter* self) {
        return self->inPursuit ? 1 : 0;
    }

    static float CPA_THISCALL GetTimeSinceTargetSeen(
        PlayerPursuitAiAdapter* self) {
        return self->targetSeenAt
            ? static_cast<float>(GetTickCount() - self->targetSeenAt) *
                  0.001f
            : 0.0f;
    }

    static void CPA_THISCALL ZeroTimeSinceTargetSeen(
        PlayerPursuitAiAdapter* self) {
        self->targetSeenAt = GetTickCount();
    }

    static bool CPA_THISCALL CanSeeTarget(
        PlayerPursuitAiAdapter* self, void*) {
        return self->canSeeTarget;
    }

    static const std::uint32_t* CPA_THISCALL GetSupportGoal(
        PlayerPursuitAiAdapter* self) {
        return &self->supportGoal;
    }

    static void CPA_THISCALL SetSupportGoal(
        PlayerPursuitAiAdapter* self, std::uint32_t value) {
        self->supportGoal = value;
    }

    static void CPA_THISCALL SetWithinEngagementRadius(
        PlayerPursuitAiAdapter* self) {
        // This latch belongs to the police participant, not to the local-player
        // offender state. Once PlayerCar's pursuit target is an AI racer it is
        // safe, and necessary, to preserve the value supplied by AIPursuit.
        self->withinEngagementRadius = true;
    }

    static bool CPA_THISCALL WasWithinEngagementRadius(
        PlayerPursuitAiAdapter* self) {
        return self->withinEngagementRadius;
    }

    static constexpr std::size_t kPursuitAiSlotCount =
        static_cast<std::size_t>(PursuitAiSlot::Count);

    static std::array<void*, kPursuitAiSlotCount>& BuildVtable() {
        static std::array<void*, kPursuitAiSlotCount> table{{
            reinterpret_cast<void*>(&Destroy),
            reinterpret_cast<void*>(&StartPatrol),
            reinterpret_cast<void*>(&NoOp),
            reinterpret_cast<void*>(&NoOp),
            reinterpret_cast<void*>(&SetInPursuit),
            reinterpret_cast<void*>(&GetInPursuit),
            reinterpret_cast<void*>(&StartPursuit),
            reinterpret_cast<void*>(&NoOp),
            reinterpret_cast<void*>(&EndPursuit),
            reinterpret_cast<void*>(&GetTarget),
            reinterpret_cast<void*>(&False),
            reinterpret_cast<void*>(&GetTarget),
            reinterpret_cast<void*>(&SetInFormation),
            reinterpret_cast<void*>(&GetInFormation),
            reinterpret_cast<void*>(&SetInPosition),
            reinterpret_cast<void*>(&GetInPosition),
            reinterpret_cast<void*>(&SetPursuitOffset),
            reinterpret_cast<void*>(&GetPursuitOffset),
            reinterpret_cast<void*>(&SetInPositionGoal),
            reinterpret_cast<void*>(&GetInPositionGoal),
            reinterpret_cast<void*>(&SetInPositionOffset),
            reinterpret_cast<void*>(&GetInPositionOffset),
            reinterpret_cast<void*>(&SetBreaker),
            reinterpret_cast<void*>(&GetBreaker),
            reinterpret_cast<void*>(&SetChicken),
            reinterpret_cast<void*>(&GetChicken),
            reinterpret_cast<void*>(&SetDamagedByPerp),
            reinterpret_cast<void*>(&GetDamagedByPerp),
            reinterpret_cast<void*>(&GetSirenState),
            reinterpret_cast<void*>(&GetTimeSinceTargetSeen),
            reinterpret_cast<void*>(&ZeroTimeSinceTargetSeen),
            reinterpret_cast<void*>(&CanSeeTarget),
            reinterpret_cast<void*>(&GetSupportGoal),
            reinterpret_cast<void*>(&SetSupportGoal),
            reinterpret_cast<void*>(&SetWithinEngagementRadius),
            reinterpret_cast<void*>(&WasWithinEngagementRadius),
        }};
        return table;
    }
};

std::array<
    void*,
    static_cast<std::size_t>(PursuitAiSlot::Count)>&
PlayerPursuitAiNativeApi::Vtable() {
    return BuildVtable();
}

}  // namespace

PlayerPursuitAiAdapter::PlayerPursuitAiAdapter(LogSink logSink)
    : vtable(PlayerPursuitAiNativeApi::Vtable().data()),
      logSink(logSink) {}

void PlayerPursuitAiAdapter::StartPatrol() {
    racePursuitLocked = false;
    raceEndSuppressedLogged = false;
    inPursuit = false;
    canSeeTarget = false;
    withinEngagementRadius = false;
    requestReturnedLogged = false;
    startPursuitLogged = false;
    setInPursuitLogged = false;
}

void PlayerPursuitAiAdapter::StartPursuit(void* target) {
    if (target) pursuitTarget = target;
    inPursuit = true;
    withinEngagementRadius = false;
    targetSeenAt = GetTickCount();
}

void PlayerPursuitAiAdapter::EndPursuit() {
    racePursuitLocked = false;
    raceEndSuppressedLogged = false;
    inPursuit = false;
    inFormation = false;
    inPosition = false;
    canSeeTarget = false;
    withinEngagementRadius = false;
}

void PlayerPursuitAiAdapter::SetRacePursuitLock(
    bool enabled) {
    racePursuitLocked = enabled;
    if (enabled) {
        canSeeTarget = true;
        targetSeenAt = GetTickCount();
    } else {
        raceEndSuppressedLogged = false;
    }
}

void PlayerPursuitAiAdapter::Log(const char* message) const {
    if (logSink) logSink(message);
}

}  // namespace cpa
