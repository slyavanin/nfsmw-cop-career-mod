#pragma once
#include "audio/music/music_context.hpp"

namespace game
{
// Partial, borrowed native object. Resolve for each operation; do not allocate
// or retain it across game transitions. No C++ layout or vtable is declared.
class AudioManager
{
public:
    static AudioManager* Get();

    // Local query of the sound-control global. AudioManager's generic paused
    // state also covers Speedbreaker and does not identify the pause menu.
    static bool IsMenuPaused();

    // Live normalized profile setting. false means the settings are unreadable
    // or non-finite; the caller chooses its fallback and presentation units.
    bool ReadCarVolume(float& volume) const;
    cpa::nfs::MusicContextView GetMusicContext() const;
};
} // namespace game
