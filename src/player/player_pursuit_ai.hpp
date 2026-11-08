#pragma once
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Vehicle/VehicleInstance.h>
#include "platform/logger.hpp"


#include <windows.h>

#include "core/vector3.hpp"
#include <NFSMODSDK/Game.MW05/InterfaceSlots.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace cpa
{
class PlayerPursuitAiAdapter
{
public:
    using LogSink = void (*)(const char*);

    explicit PlayerPursuitAiAdapter(LogSink logSink);

    void StartPatrol();
    void PrepareJoin(native::AITarget* target, const CVehicle& vehicle);
    void StartPursuit(native::AITarget* target);
    void EndPursuit();
    void SetNativePursuitRetention(bool enabled);
    bool DeferNativePursuitEnd();
    bool IsNativePursuitEndDeferred() const;
    void ClearDeferredNativePursuitEnd();
    void NFSLog(const char* message) const;

    // This layout is consumed through the native IPursuitAI vtable. Keep the
    // vtable and COM owner as the first two 32-bit fields.
    void** vtable = nullptr;
    native::SimObject* comObject = nullptr;
    native::AITarget* pursuitTarget = nullptr;
    CVehicle targetVehicle;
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

static_assert(std::is_standard_layout_v<CVehicle>);
static_assert(sizeof(CVehicle) == 2 * sizeof(void*));
static_assert(std::is_standard_layout_v<PlayerPursuitAiAdapter>);
static_assert(offsetof(PlayerPursuitAiAdapter, vtable) == 0);
static_assert(offsetof(PlayerPursuitAiAdapter, comObject) == sizeof(void*));
} // namespace cpa
