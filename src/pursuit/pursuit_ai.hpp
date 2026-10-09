#pragma once

#include "platform/calling_conventions.hpp"
#include "platform/mw05/types.hpp"
#include "ai/ai_command_result.hpp"

namespace cpa::nfs
{
class IVehicleAIView;
class CAITarget;

// IPursuitAI is a secondary AICopCar interface, distinct from IVehicleAI.
// Keep the supported-build interface adjustment and native StartPursuit ABI here.
class IPursuitAIView final
{
public:
    using NativeType = native::IPursuitAI;
    using StartPursuitFunction = void(CPA_THISCALL*)(NativeType*, native::AITarget*, native::ISimable*);

    explicit IPursuitAIView(NativeType* object = nullptr) :
        m_object(object)
    {
    }

    NativeType* GetNativeObject() const;
    IVehicleAIView GetVehicleAI() const;
    // Simulation-thread transitions for verified cop cars. The caller owns
    // removal from the old pursuit before Patrol. StartPursuit requires that
    // the native manager has already attached this unit to the target's pursuit.
    AICommandResult StartPatrol() const;
    AICommandResult StartPursuit(const CAITarget& target) const;

private:
    NativeType* m_object = nullptr;
};
} // namespace cpa::nfs
