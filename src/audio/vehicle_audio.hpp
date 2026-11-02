#pragma once
#include "platform/sdk.hpp"

#include <NFSMODSDK/Game.MW05/AudioObjects.h>

namespace cpa::nfs
{
// Borrowed list from the current world. Do not retain it across world loading.
class ActiveVehicleAudioList final
{
public:
    static ActiveVehicleAudioList Get();

    int GetCount() const
    {
        return m_count;
    }

    mw05::ActiveVehicleAudioComponent* GetComponent(int index) const;

private:
    mw05::ActiveVehicleAudioComponent** m_data = nullptr;
    int m_count = 0;
};
} // namespace cpa::nfs
