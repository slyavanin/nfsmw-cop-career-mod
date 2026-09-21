#include "platform/mw05/types.hpp"
#include "game/platform_system.hpp"
#include "game/game.hpp"

namespace cpa::runtime
{
using nfs::GRaceStatusView;
using nfs::ISimableView;
using nfs::IVehicleView;

using namespace cpa::hooks;

void CPA_CDECL CPlatformSystem::HookSetSoundControlFlag(int enabled, int flagIndex, int source)
{
    g_pGame->pSound->OnSetSoundControlFlag(enabled, flagIndex, source);
}

void CPA_THISCALL CPlatformSystem::HookSoundAiSyncPursuit(native::SoundAI* soundAi)
{
    g_pGame->pSound->OnSoundAiSyncPursuit(soundAi);
}

void CPA_THISCALL CPlatformSystem::HookSoundAiUpdateVoiceActors(native::SoundAI* soundAi)
{
    g_pGame->pSound->OnSoundAiUpdateVoiceActors(soundAi);
}

void CPA_THISCALL CPlatformSystem::HookSoundAiUpdatePoliceVehicles(native::SoundAI* soundAi)
{
    g_pGame->pSound->OnSoundAiUpdatePoliceVehicles(soundAi);
}

void CPA_THISCALL CPlatformSystem::HookMusicFlowSetControl(native::MusicFlow* musicFlow, const void* message)
{
    g_pGame->pSound->OnMusicFlowSetControl(musicFlow, message);
}

void CPA_THISCALL CPlatformSystem::HookMusicFlowStopInteractive(native::MusicFlow* musicFlow)
{
    g_pGame->pSound->OnMusicFlowStopInteractive(musicFlow);
}

void CPA_THISCALL CPlatformSystem::HookMusicFlowStartLicensed(native::MusicFlow* musicFlow, std::uint32_t eventId)
{
    g_pGame->pSound->OnMusicFlowStartLicensed(musicFlow, eventId);
}

void CPA_THISCALL CPlatformSystem::HookEaxCopLostVisual(native::EAXCop* eaxCop)
{
    g_pGame->pSound->OnEaxCopLostVisual(eaxCop);
}

bool CPA_THISCALL CPlatformSystem::HookBuildVehicleAudioSnapshot(
    game::ActiveVehicleAudioComponent* component,
    game::VehicleAudioSnapshot* snapshot
)
{
    return g_pGame->pSound->OnBuildVehicleAudioSnapshot(component, snapshot);
}

void CPA_THISCALL CPlatformSystem::HookInitializeCarSfxContainer(
    game::CARSFX_Container* self,
    std::uint32_t componentMask
)
{
    g_pGame->pSound->OnInitializeCarSfxContainer(self, componentMask);
}

void CPA_THISCALL CPlatformSystem::HookCarSfxSirenBind(game::CARSFX_Siren* self, game::CARSFX_Container* owner)
{
    g_pGame->pSound->OnCarSfxSirenBind(self, owner);
}

void CPlatformSystem::OnMusicStopOriginalReady()
{
    auto& self = *g_pGame->pPlatform;
    g_pGame->pSound->pMusic->SetStopInteractiveOriginal(self.m_hooks.m_pMusicFlowStopInteractive);
}
} // namespace cpa::runtime
