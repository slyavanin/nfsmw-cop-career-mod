#include "audio/music/music_context.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
bool MusicContextView::ReadPursuitReferences(int& count) const
{
    if (!GameMemory::IsReadable(m_object, mw05::layout::AudioManagerPursuitScoreReferences + sizeof(int)))
    {
        return false;
    }
    count = mw05::GetField<int>(m_object, mw05::layout::AudioManagerPursuitScoreReferences);
    return true;
}

bool MusicContextView::SetPursuitReferences(int count) const
{
    int previous = 0;
    if (!ReadPursuitReferences(previous))
    {
        return false;
    }
    mw05::GetField<int>(m_object, mw05::layout::AudioManagerPursuitScoreReferences) = count;
    return true;
}
} // namespace cpa::nfs
