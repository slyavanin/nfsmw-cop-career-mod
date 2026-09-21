#include "player/police_player.hpp"
#include "game/game.hpp"

namespace cpa
{
CPolicePlayer::CPolicePlayer(PlayerPursuitAiAdapter::LogSink pLogSink) :
    m_pursuitAI(pLogSink)
{
}

void CPolicePlayer::Bind(
    NFSPluginSDK::MW05::ISimable* pSimable,
    NFSPluginSDK::MW05::IVehicle* pVehicle,
    native::SimObject* pAIObject
)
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

bool CPolicePlayer::IsBoundTo(NFSPluginSDK::MW05::ISimable* pSimable, NFSPluginSDK::MW05::IVehicle* pVehicle) const
{
    return m_pSimable == pSimable && m_pVehicle == pVehicle;
}

NFSPluginSDK::MW05::ISimable* CPolicePlayer::GetSimable() const
{
    return m_pSimable;
}

NFSPluginSDK::MW05::IVehicle* CPolicePlayer::GetVehicle() const
{
    return m_pVehicle;
}

native::SimObject* CPolicePlayer::GetAIObject() const
{
    return m_pAIObject;
}

nfs::ISimableView CPolicePlayer::GetSimableObject() const
{
    return g_pGame->pVehicles->GetSimable(m_pSimable);
}

nfs::IVehicleView CPolicePlayer::GetVehicleObject() const
{
    return g_pGame->pVehicles->GetVehicle(m_pVehicle);
}

nfs::IVehicleAIView CPolicePlayer::GetVehicleAI() const
{
    return GetVehicleObject().GetAIVehiclePtr();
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
