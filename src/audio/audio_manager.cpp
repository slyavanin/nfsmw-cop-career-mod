#include "audio/audio_manager.hpp"

#include <cmath>
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/AudioObjects.h>
#include <NFSMODSDK/Game.MW05/Addresses.h>
#include <NFSMODSDK/Game.MW05/Constants.h>
#include <NFSMODSDK/Game.MW05/Layouts.h>

namespace game
{
AudioManager* AudioManager::Get()
{
    auto** slot = reinterpret_cast<AudioManager**>(cpa::GameMemory::Rebase(mw05::address::global::AudioManager));
    if (!cpa::GameMemory::IsReadable(slot) || !cpa::GameMemory::IsReadable(*slot, mw05::layout::AudioManagerSettingsExtent))
    {
        return nullptr;
    }
    return *slot;
}

bool AudioManager::IsMenuPaused()
{
    const auto* flags = reinterpret_cast<const std::uint32_t*>(cpa::GameMemory::Rebase(
        mw05::address::global::SoundControlFlags
    ));
    return cpa::GameMemory::IsReadable(flags, sizeof(*flags)) && (*flags & mw05::sound_control_flag::PauseMenu) != 0;
}

bool AudioManager::ReadCarVolume(float& volume) const
{
    // AOCarVol::OnChange (0x50F320) publishes the profile audio block through
    // 0x4AECB0. AudioManager +0x24 points to it; car volume is at block +0x18.
    volume = 0.0f;
    if (!cpa::GameMemory::IsReadable(this, mw05::layout::AudioManagerSettingsExtent))
    {
        return false;
    }
    const auto* settings = mw05::GetField<void*>(this, mw05::layout::AudioManagerSettings);
    if (!cpa::GameMemory::IsReadable(settings, mw05::layout::AudioSettingsCarVolumeExtent))
    {
        return false;
    }
    const float value = mw05::GetField<float>(settings, mw05::layout::AudioSettingsCarVolume);
    if (!std::isfinite(value))
    {
        return false;
    }
    volume = value;
    return true;
}

cpa::nfs::MusicContextView AudioManager::GetMusicContext() const
{
    return cpa::nfs::MusicContextView(
        cpa::GameMemory::IsReadable(this, mw05::layout::AudioManagerMusicContext + sizeof(void*))
            ? mw05::GetField<cpa::native::MusicContext*>(this, mw05::layout::AudioManagerMusicContext)
            : nullptr
    );
}
} // namespace game
