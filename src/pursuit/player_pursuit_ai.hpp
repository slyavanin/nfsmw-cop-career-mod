#pragma once

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace cpa {

struct Vector3 {
    float x;
    float y;
    float z;
};

enum class PursuitAiSlot : std::size_t {
    Destroy,
    StartPatrol,
    NoOp02,
    NoOp03,
    SetInPursuit,
    GetInPursuit,
    StartPursuit,
    NoOp07,
    EndPursuit,
    GetTarget,
    False10,
    GetTargetAlias,
    SetInFormation,
    GetInFormation,
    SetInPosition,
    GetInPosition,
    SetPursuitOffset,
    GetPursuitOffset,
    SetInPositionGoal,
    GetInPositionGoal,
    SetInPositionOffset,
    GetInPositionOffset,
    SetBreaker,
    GetBreaker,
    SetChicken,
    GetChicken,
    SetDamagedByPerp,
    GetDamagedByPerp,
    GetSirenState,
    GetTimeSinceTargetSeen,
    ZeroTimeSinceTargetSeen,
    CanSeeTarget,
    GetSupportGoal,
    SetSupportGoal,
    SetWithinEngagementRadius,
    WasWithinEngagementRadius,
    Count
};

class PlayerPursuitAiAdapter {
public:
    using LogSink = void (*)(const char*);

    explicit PlayerPursuitAiAdapter(LogSink logSink);

    void StartPatrol();
    void StartPursuit(void* target);
    void EndPursuit();
    void SetNativePursuitRetention(bool enabled);
    bool DeferNativePursuitEnd();
    bool NativePursuitEndDeferred() const;
    void ClearDeferredNativePursuitEnd();
    void Log(const char* message) const;

    // This layout is consumed through the native IPursuitAI vtable. Keep the
    // vtable and COM owner as the first two 32-bit fields.
    void** vtable = nullptr;
    void* comObject = nullptr;
    void* pursuitTarget = nullptr;
    void* targetSimable = nullptr;
    void* targetVehicle = nullptr;
    bool inPursuit = false;
    bool inFormation = false;
    bool inPosition = false;
    bool breaker = false;
    bool chicken = false;
    bool damagedByPerp = false;
    bool withinEngagementRadius = false;
    bool canSeeTarget = false;
    Vector3 pursuitOffset{};
    Vector3 inPositionOffset{};
    std::uint32_t inPositionGoal = 0;
    std::uint32_t supportGoal = 0;
    DWORD targetSeenAt = 0;
    bool requestReturnedLogged = false;
    bool startPursuitLogged = false;
    bool setInPursuitLogged = false;
    bool retainNativePursuit = false;
    bool nativePursuitEndDeferred = false;
    bool nativePursuitEndDeferredLogged = false;
    LogSink logSink = nullptr;
};

static_assert(std::is_standard_layout_v<PlayerPursuitAiAdapter>);
static_assert(offsetof(PlayerPursuitAiAdapter, vtable) == 0);
static_assert(
    offsetof(PlayerPursuitAiAdapter, comObject) == sizeof(void*));

}  // namespace cpa
