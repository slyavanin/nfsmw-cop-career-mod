#pragma once
#include "platform/sdk.hpp"
#include "vehicle/vehicle_instance.hpp"

#include "player/police_player_types.hpp"

#include <windows.h>

#include "vehicle/vehicle.hpp"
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

    NFSMODSDK::MW05::ISimable* GetSimable() const;
    NFSMODSDK::MW05::IVehicle* GetVehicle() const;
    native::SimObject* GetAIObject() const;
    const CVehicle& GetTransport() const { return m_vehicle; }
    nfs::IVehicleAIView GetVehicleAI() const;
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
