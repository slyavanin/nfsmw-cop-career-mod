#pragma once

#include "platform/calling_conventions.hpp"
#include "platform/mw05/types.hpp"

namespace cpa::nfs
{
class IVehicleAIView;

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
    void StartPursuit(StartPursuitFunction original, native::AITarget* target, native::ISimable* simable) const;

private:
    NativeType* m_object = nullptr;
};
} // namespace cpa::nfs
