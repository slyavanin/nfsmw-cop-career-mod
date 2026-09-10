#pragma once

#include <windows.h>

#include "nfs/vehicle.hpp"
#include "pursuit/player_attachable.hpp"
#include "pursuit/player_pursuit_ai.hpp"
#include "pursuit/police_unit_sound_registration.hpp"

namespace cpa
{

struct SPolicePlayerInterfaces
{
    void* m_pAttachable = nullptr;
    void* m_pPursuitAI = nullptr;
    void* m_pPerpetrator = nullptr;
};

struct SPolicePlayerDiagnostics
{
    bool m_bPursuitAIExposed = false;
    bool m_bAttachableExposed = false;
    bool m_bNativeAttachablePreserved = false;
    bool m_bPerpetratorSuppressed = false;
    bool m_bPursuitSightSynchronized = false;
    bool m_bUnsafeAiRosterOwnershipLogged = false;
    bool m_bOffenderPursuitIsolationFailureLogged = false;
    bool m_bSoundRegistrationFailed = false;
    DWORD m_dwNextSoundRegistrationAttempt = 0;
    void* m_pRejectedSoundActivity = nullptr;
    void* m_pRejectedSoundVehicle = nullptr;
    void* m_pRejectedSoundSimable = nullptr;
};

struct SPolicePlayerLights
{
    void* m_pVehicle = nullptr;
    std::uint32_t m_nActiveChannels = 0u;
};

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
