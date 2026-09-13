#pragma once

namespace cpa::nfs
{
// Native QueryInterface identity tokens, not pointers to interface instances.
// Their internal representation is unrecovered. Resolve after image setup;
// the player adapter borrows these tokens and never frees them.
struct VehicleInterfaceHandles final
{
    static VehicleInterfaceHandles Resolve();
    bool IsValid() const;

    void* m_pAttachable = nullptr;
    void* m_pPursuitAI = nullptr;
    void* m_pPerpetrator = nullptr;
};
} // namespace cpa::nfs
