#pragma once
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Vehicle/VehicleInstance.h>

#include "player/police_player_types.hpp"

#include <windows.h>

#include <NFSMODSDK/Game.MW05/Vehicle/Vehicle.h>
#include "player/player_attachable.hpp"
#include "player/player_pursuit_ai.hpp"

namespace cpa
{
// Owns the native identity and sidecar interfaces of the local PlayerCar.
// PlayerCar itself remains owned by the game; this object never assumes
// ownership of Simable, IVehicle or AIVehicleHuman memory.
class CPolicePlayer final
{
public:
    explicit CPolicePlayer(PlayerPursuitAiAdapter::LogSink pLogSink);

    void Bind(
        const CVehicle& vehicle,
        native::SimObject* pAIObject
    );
    void UnbindWorldObjects();
    void Clear();
    bool IsBound() const;
    bool IsBoundTo(const CVehicle& vehicle) const;

    native::ISimable* GetSimable() const;
    native::IVehicle* GetVehicle() const;
    native::SimObject* GetAIObject() const;
    const CVehicle& GetTransport() const { return m_vehicle; }
    nfs::IVehicleAI GetVehicleAI() const;
    void SetAIObject(native::SimObject* pAIObject);

    PlayerPursuitAiAdapter& GetPursuitAI();
    PlayerAttachableAdapter& GetAttachable();
    SPolicePlayerInterfaces& GetInterfaces();
    SPolicePlayerDiagnostics& GetDiagnostics();
    SPolicePlayerLights& GetLights();

private:
    CVehicle m_vehicle;
    native::SimObject* m_pAIObject = nullptr;
    PlayerPursuitAiAdapter m_pursuitAI;
    PlayerAttachableAdapter m_attachable;
    SPolicePlayerInterfaces m_interfaces;
    SPolicePlayerDiagnostics m_diagnostics;
    SPolicePlayerLights m_lights;
};
} // namespace cpa
