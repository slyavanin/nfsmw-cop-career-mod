#pragma once
#include "platform/mw05/types.hpp"

namespace cpa::nfs
{
// Native QueryInterface identity tokens, not pointers to interface instances.
// Their internal representation is unrecovered. Resolve after image setup;
// the player adapter borrows these tokens and never frees them.
struct VehicleInterfaceHandles final
{
    static VehicleInterfaceHandles Resolve();
    bool IsValid() const;

    native::InterfaceHandle* m_pAttachable = nullptr;
    native::InterfaceHandle* m_pPursuitAI = nullptr;
    native::InterfaceHandle* m_pPerpetrator = nullptr;
};
} // namespace cpa::nfs
