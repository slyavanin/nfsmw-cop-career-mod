#pragma once

#include "nfs/mw05/types.hpp"

#include "runtime/types/police_player_context.hpp"

#include "runtime/enums/police_player_lifecycle_enums.hpp"

#include <cstdint>

namespace cpa
{
// Authoritative lifetime of the virtual police unit represented by PlayerCar.
// Native PlayerCar ownership remains with LocalPlayer; this object only tracks
// when sidecar police interfaces may be exposed and which world generation
// owns their non-owning pointers.
class CPolicePlayerLifecycle final
{
public:
    void SetCoreCapabilities(const SPolicePlayerCoreCapabilities& capabilities);
    bool IsCoreReady() const;
    bool ShouldRun(const SPolicePlayerFrameContext& frame) const;

    bool BeginBinding(native::ISimable* pSimable, native::IVehicle* pVehicle);
    void EnterPatrol();
    void EnterPursuit();
    void Suspend();
    void Detach();

    bool HoldsPoliceRole() const;
    bool IsRuntimeActive() const;
    bool WasRaceActive() const;
    void SetRaceActive(bool bActive);
    bool IsBoundTo(native::ISimable* pSimable, native::IVehicle* pVehicle) const;

    EPolicePlayerLifecyclePhase GetPhase() const;
    std::uint32_t GetWorldGeneration() const;

private:
    void AdvanceGeneration();

    SPolicePlayerCoreCapabilities m_capabilities;
    EPolicePlayerLifecyclePhase m_phase = EPolicePlayerLifecyclePhase::Detached;
    native::ISimable* m_pSimable = nullptr;
    native::IVehicle* m_pVehicle = nullptr;
    std::uint32_t m_nWorldGeneration = 0;
    bool m_bRaceActive = false;
};
} // namespace cpa
