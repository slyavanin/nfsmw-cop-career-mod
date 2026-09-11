#include "player/police_player.hpp"

namespace cpa
{

CPolicePlayer::CPolicePlayer(PlayerPursuitAiAdapter::LogSink pLogSink)
    : m_pursuitAI(pLogSink)
{
}

void CPolicePlayer::Bind(void* pSimable, void* pVehicle, void* pAIObject)
{
    m_pSimable = pSimable;
    m_pVehicle = pVehicle;
    SetAIObject(pAIObject);
}

void CPolicePlayer::UnbindWorldObjects()
{
    m_pVehicle = nullptr;
    m_pSimable = nullptr;
}

void CPolicePlayer::Clear()
{
    m_pursuitAI.EndPursuit();
    m_pursuitAI.pursuitTarget = nullptr;
    m_pursuitAI.targetSimable = nullptr;
    m_pursuitAI.targetVehicle = nullptr;
    m_pursuitAI.comObject = nullptr;
    m_attachable.Reset();
    m_attachable.SetComObject(nullptr);
    m_interfaces = {};
    m_diagnostics = {};
    m_lights = {};
    m_pAIObject = nullptr;
    m_pVehicle = nullptr;
    m_pSimable = nullptr;
}

bool CPolicePlayer::IsBound() const
{
    return m_pSimable != nullptr && m_pVehicle != nullptr;
}

bool CPolicePlayer::IsBoundTo(void* pSimable, void* pVehicle) const
{
    return m_pSimable == pSimable && m_pVehicle == pVehicle;
}

void* CPolicePlayer::GetSimable() const
{
    return m_pSimable;
}

void* CPolicePlayer::GetVehicle() const
{
    return m_pVehicle;
}

void* CPolicePlayer::GetAIObject() const
{
    return m_pAIObject;
}

nfs::ISimableView CPolicePlayer::GetSimableObject() const
{
    return nfs::ISimableView(m_pSimable);
}

nfs::IVehicleView CPolicePlayer::GetVehicleObject() const
{
    return nfs::IVehicleView(m_pVehicle);
}

nfs::IVehicleAIView CPolicePlayer::GetVehicleAI() const
{
    return GetVehicleObject().GetAIVehiclePtr();
}

void CPolicePlayer::SetAIObject(void* pAIObject)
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

PoliceUnitSoundRegistration& CPolicePlayer::GetSoundRegistration()
{
    return m_soundRegistration;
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
