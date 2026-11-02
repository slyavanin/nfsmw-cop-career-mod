#include "platform/sdk.hpp"
#include "player/police_player.hpp"

namespace cpa
{
CPolicePlayer::CPolicePlayer(PlayerPursuitAiAdapter::LogSink pLogSink) :
    m_pursuitAI(pLogSink)
{
}

void CPolicePlayer::Bind(
    const CVehicle& vehicle,
    native::SimObject* pAIObject
)
{
    m_vehicle = vehicle;
    SetAIObject(pAIObject);
}

void CPolicePlayer::UnbindWorldObjects()
{
    m_vehicle = {};
}

void CPolicePlayer::Clear()
{
    m_pursuitAI.EndPursuit();
    m_pursuitAI.pursuitTarget = nullptr;
    m_pursuitAI.targetVehicle = {};
    m_pursuitAI.comObject = nullptr;
    m_attachable.Reset();
    m_attachable.SetComObject(nullptr);
    m_interfaces = {};
    m_diagnostics = {};
    m_lights = {};
    m_pAIObject = nullptr;
    m_vehicle = {};
}

bool CPolicePlayer::IsBound() const
{
    return m_vehicle.IsValid();
}

bool CPolicePlayer::IsBoundTo(const CVehicle& vehicle) const
{
    return m_vehicle.IsSame(vehicle);
}

NFSMODSDK::MW05::ISimable* CPolicePlayer::GetSimable() const
{
    return m_vehicle.GetNativeSimable();
}

NFSMODSDK::MW05::IVehicle* CPolicePlayer::GetVehicle() const
{
    return m_vehicle.GetNativeVehicle();
}

native::SimObject* CPolicePlayer::GetAIObject() const
{
    return m_pAIObject;
}

nfs::IVehicleAIView CPolicePlayer::GetVehicleAI() const
{
    return m_vehicle.GetAI();
}

void CPolicePlayer::SetAIObject(native::SimObject* pAIObject)
{
    m_pAIObject = pAIObject;
    m_pursuitAI.comObject = pAIObject;
    m_attachable.SetComObject(pAIObject);
}

PlayerPursuitAiAdapter& CPolicePlayer::GetPursuitAI()
{
    return m_pursuitAI;
}

PlayerAttachableAdapter& CPolicePlayer::GetAttachable()
{
    return m_attachable;
}

SPolicePlayerInterfaces& CPolicePlayer::GetInterfaces()
{
    return m_interfaces;
}

SPolicePlayerDiagnostics& CPolicePlayer::GetDiagnostics()
{
    return m_diagnostics;
}

SPolicePlayerLights& CPolicePlayer::GetLights()
{
    return m_lights;
}
} // namespace cpa
