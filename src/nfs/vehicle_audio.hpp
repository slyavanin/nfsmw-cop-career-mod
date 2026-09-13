#pragma once

#include "nfs/mw05/audio_objects.hpp"

namespace cpa::nfs
{
// Borrowed list from the current world. Do not retain it across world loading.
class ActiveVehicleAudioList final
{
public:
    static ActiveVehicleAudioList Get();

    int GetCount() const { return m_count; }

    game::ActiveVehicleAudioComponent* GetComponent(int index) const;
    native::ISimable* GetSimable(int index) const;

private:
    game::ActiveVehicleAudioComponent** m_data = nullptr;
    int m_count = 0;
};
} // namespace cpa::nfs
