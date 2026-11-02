#include "platform/sdk.hpp"
#include "game/platform_system.hpp"
#include "game/game.hpp"

namespace cpa::runtime
{
using nfs::GRaceStatusView;
using nfs::ISimableView;
using nfs::IVehicleView;

using namespace cpa::hooks;

void NFSMOD_CDECL CPlatformSystem::HookSetSoundControlFlag(int enabled, int flagIndex, int source)
{
    g_pGame->pSound->OnSetSoundControlFlag(enabled, flagIndex, source);
}

void NFSMOD_THISCALL CPlatformSystem::HookSoundAiSyncPursuit(native::SoundAI* soundAi)
{
    g_pGame->pSound->OnSoundAiSyncPursuit(soundAi);
}

void NFSMOD_THISCALL CPlatformSystem::HookSoundAiUpdateVoiceActors(native::SoundAI* soundAi)
{
    g_pGame->pSound->OnSoundAiUpdateVoiceActors(soundAi);
}

void NFSMOD_THISCALL CPlatformSystem::HookSoundAiUpdatePoliceVehicles(native::SoundAI* soundAi)
{
    g_pGame->pSound->OnSoundAiUpdatePoliceVehicles(soundAi);
}

void NFSMOD_THISCALL CPlatformSystem::HookMusicFlowSetControl(native::MusicFlow* musicFlow, const void* message)
{
    g_pGame->pSound->OnMusicFlowSetControl(musicFlow, message);
}

void NFSMOD_THISCALL CPlatformSystem::HookMusicFlowStopInteractive(native::MusicFlow* musicFlow)
{
    g_pGame->pSound->OnMusicFlowStopInteractive(musicFlow);
}

void NFSMOD_THISCALL CPlatformSystem::HookMusicFlowStartLicensed(native::MusicFlow* musicFlow, std::uint32_t eventId)
{
    g_pGame->pSound->OnMusicFlowStartLicensed(musicFlow, eventId);
}

void NFSMOD_THISCALL CPlatformSystem::HookEaxCopLostVisual(native::EAXCop* eaxCop)
{
    g_pGame->pSound->OnEaxCopLostVisual(eaxCop);
}

bool NFSMOD_THISCALL CPlatformSystem::HookBuildVehicleAudioSnapshot(
    mw05::ActiveVehicleAudioComponent* component,
    mw05::VehicleAudioSnapshot* snapshot
)
{
    return g_pGame->pSound->OnBuildVehicleAudioSnapshot(component, snapshot);
}

void NFSMOD_THISCALL CPlatformSystem::HookInitializeCarSfxContainer(
    mw05::CARSFX_Container* self,
    std::uint32_t componentMask
)
{
    g_pGame->pSound->OnInitializeCarSfxContainer(self, componentMask);
}

void NFSMOD_THISCALL CPlatformSystem::HookCarSfxSirenBind(mw05::CARSFX_Siren* self, mw05::CARSFX_Container* owner)
{
    g_pGame->pSound->OnCarSfxSirenBind(self, owner);
}

void CPlatformSystem::OnMusicStopOriginalReady()
{
    auto& self = *g_pGame->pPlatform;
    g_pGame->pSound->pMusic->SetStopInteractiveOriginal(self.m_hooks.m_pMusicFlowStopInteractive);
}
} // namespace cpa::runtime
