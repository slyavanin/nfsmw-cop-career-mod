#pragma once
#include "platform/sdk.hpp"

#include <NFSMODSDK/Game.MW05/Vehicle/VehicleInstance.h>

#include "player/police_player_context.hpp"

#include "player/police_player_lifecycle_enums.hpp"

#include <cstdint>

namespace cpa
{
// Authoritative lifetime of the virtual police unit represented by PlayerCar.
// Native PlayerCar ownership remains with LocalPlayer; this object only tracks
// when sidecar police interfaces may be exposed. World lifetime belongs to CWorldSystem.
class CPolicePlayerLifecycle final
{
public:
    void SetCoreCapabilities(const SPolicePlayerCoreCapabilities& capabilities);
    bool IsCoreReady() const;
    bool ShouldRun(const SPolicePlayerFrameContext& frame) const;

    bool BeginBinding(const CVehicle& vehicle);
    void EnterPatrol();
    void EnterPursuit();
    void Suspend();
    void Detach();

    bool HoldsPoliceRole() const;
    bool IsRuntimeActive() const;
    bool WasRaceActive() const;
    void SetRaceActive(bool bActive);
    bool IsBoundTo(const CVehicle& vehicle) const;

    EPolicePlayerLifecyclePhase GetPhase() const;

private:
    SPolicePlayerCoreCapabilities m_capabilities;
    EPolicePlayerLifecyclePhase m_phase = EPolicePlayerLifecyclePhase::Detached;
    CVehicle m_vehicle;
    bool m_bRaceActive = false;
};
} // namespace cpa
