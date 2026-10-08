#include "audio/audio_manager.hpp"

#include <cmath>
#include "platform/game_memory.hpp"
#include "platform/mw05/audio_objects.hpp"
#include "platform/mw05/addresses.hpp"
#include "platform/mw05/constants.hpp"
#include "platform/mw05/layouts.hpp"

namespace game
{
AudioManager* AudioManager::Get()
{
    auto** slot = reinterpret_cast<AudioManager**>(cpa::GameMemory::Rebase(address::global::AudioManager));
    if (!cpa::GameMemory::IsReadable(slot) || !cpa::GameMemory::IsReadable(*slot, layout::AudioManagerSettingsExtent))
    {
        return nullptr;
    }
    return *slot;
}

bool AudioManager::IsMenuPaused()
{
    const auto* flags = reinterpret_cast<const std::uint32_t*>(cpa::GameMemory::Rebase(
        address::global::SoundControlFlags
    ));
    return cpa::GameMemory::IsReadable(flags, sizeof(*flags)) && (*flags & sound_control_flag::PauseMenu) != 0;
}

bool AudioManager::ReadCarVolume(float& volume) const
{
    // AOCarVol::OnChange (0x50F320) publishes the profile audio block through
    // 0x4AECB0. AudioManager +0x24 points to it; car volume is at block +0x18.
    volume = 0.0f;
    if (!cpa::GameMemory::IsReadable(this, layout::AudioManagerSettingsExtent))
    {
        return false;
    }
    const auto* settings = GetField<void*>(this, layout::AudioManagerSettings);
    if (!cpa::GameMemory::IsReadable(settings, layout::AudioSettingsCarVolumeExtent))
    {
        return false;
    }
    const float value = GetField<float>(settings, layout::AudioSettingsCarVolume);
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
        cpa::GameMemory::IsReadable(this, layout::AudioManagerMusicContext + sizeof(void*))
            ? GetField<cpa::native::MusicContext*>(this, layout::AudioManagerMusicContext)
            : nullptr
    );
}
} // namespace game
