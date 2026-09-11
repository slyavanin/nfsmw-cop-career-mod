#pragma once

#include "player/types/police_player_types.hpp"

#include <windows.h>

#include "nfs/vehicle.hpp"
#include "pursuit/player_attachable.hpp"
#include "pursuit/player_pursuit_ai.hpp"
#include "pursuit/police_unit_sound_registration.hpp"

namespace cpa
{

// Owns the native identity and sidecar interfaces of the local PlayerCar.
// PlayerCar itself remains owned by the game; this object never assumes
// ownership of Simable, IVehicle or AIVehicleHuman memory.
class CPolicePlayer final
{
public:
    explicit CPolicePlayer(PlayerPursuitAiAdapter::LogSink pLogSink);

    void Bind(void* pSimable, void* pVehicle, void* pAIObject);
    void UnbindWorldObjects();
    void Clear();
    bool IsBound() const;
    bool IsBoundTo(void* pSimable, void* pVehicle) const;

    void* GetSimable() const;
    void* GetVehicle() const;
    void* GetAIObject() const;
    nfs::ISimableView GetSimableObject() const;
    nfs::IVehicleView GetVehicleObject() const;
    nfs::IVehicleAIView GetVehicleAI() const;
    void SetAIObject(void* pAIObject);

    PlayerPursuitAiAdapter& GetPursuitAI();
    PlayerAttachableAdapter& GetAttachable();
    PoliceUnitSoundRegistration& GetSoundRegistration();
    SPolicePlayerInterfaces& GetInterfaces();
    SPolicePlayerDiagnostics& GetDiagnostics();
    SPolicePlayerLights& GetLights();

private:
    void* m_pSimable = nullptr;
    void* m_pVehicle = nullptr;
    void* m_pAIObject = nullptr;
    PlayerPursuitAiAdapter m_pursuitAI;
    PlayerAttachableAdapter m_attachable;
    PoliceUnitSoundRegistration m_soundRegistration;
    SPolicePlayerInterfaces m_interfaces;
    SPolicePlayerDiagnostics m_diagnostics;
    SPolicePlayerLights m_lights;
};

} // namespace cpa
