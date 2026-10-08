#include "audio/music/music_context.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
bool MusicContextView::ReadPursuitReferences(int& count) const
{
    if (!GameMemory::IsReadable(m_object, game::layout::AudioManagerPursuitScoreReferences + sizeof(int)))
    {
        return false;
    }
    count = game::GetField<int>(m_object, game::layout::AudioManagerPursuitScoreReferences);
    return true;
}

bool MusicContextView::SetPursuitReferences(int count) const
{
    int previous = 0;
    if (!ReadPursuitReferences(previous))
    {
        return false;
    }
    game::GetField<int>(m_object, game::layout::AudioManagerPursuitScoreReferences) = count;
    return true;
}
} // namespace cpa::nfs
