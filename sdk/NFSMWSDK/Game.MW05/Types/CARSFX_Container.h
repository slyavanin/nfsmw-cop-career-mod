#pragma once

#include <NFSMWSDK/Game.MW05/Types.h>
#include <NFSMWSDK/Game.MW05/Types/VehicleAudioState.h>
#include <NFSMWSDK/Game.MW05/Types/CARSFX_Context.h>
#include <NFSMWSDK/Game.MW05/Types/CARSFX_Component.h>
#include <NFSMWSDK/Game.MW05/Types/CARSFX_Siren.h>

#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05
{
class CARSFX_Container
{
public:
    enum class SirenPreparationStatus
    {
        Existing,
        Created,
        InvalidState,
        UnsupportedMixers,
        UnsupportedFactory
    };

    // Local composition operation over recovered native calls, not an EA symbol.
    // A newly attached siren still requires mixer assignment and Initialize().
    SirenPreparationStatus PrepareSiren(CARSFX_Siren*& siren);
    // Local classification using the recovered context/state type fields.
    bool IsPlayerAudio() const;

    static constexpr std::size_t ContextOffset = 0x0Cu;
    static constexpr std::size_t ChannelOffset = 0x10u;
    static constexpr std::size_t OwnerTypeOffset = 0x14u;
    static constexpr std::size_t PrimaryComponentsOffset = 0x20u;
    static constexpr std::size_t ActiveComponentsOffset = 0x24u;
    static constexpr std::size_t ActiveComponentCountOffset = 0x2Cu;
    static constexpr std::size_t PrimaryComponentCountOffset = 0x30u;
    static constexpr std::size_t StateOffset = 0x34u;
    static constexpr std::size_t ActiveOffset = 0x38u;
    static constexpr std::size_t AudioFrameSecondsOffset = 0x40u;
    static constexpr std::size_t MinimumReadableSize = 0x44u;

    CARSFX_Context* GetContext() const
    {
        return GetField<CARSFX_Context*>(this, ContextOffset);
    }

    int GetChannel() const
    {
        return GetField<int>(this, ChannelOffset);
    }

    int GetOwnerType() const
    {
        return GetField<int>(this, OwnerTypeOffset);
    }

    CARSFX_Component*& GetPrimaryComponents()
    {
        return GetField<CARSFX_Component*>(this, PrimaryComponentsOffset);
    }

    CARSFX_Component* GetPrimaryComponents() const
    {
        return GetField<CARSFX_Component*>(this, PrimaryComponentsOffset);
    }

    CARSFX_Component*& GetActiveComponents()
    {
        return GetField<CARSFX_Component*>(this, ActiveComponentsOffset);
    }

    CARSFX_Component* GetActiveComponents() const
    {
        return GetField<CARSFX_Component*>(this, ActiveComponentsOffset);
    }

    int& GetActiveComponentCount()
    {
        return GetField<int>(this, ActiveComponentCountOffset);
    }

    int GetActiveComponentCount() const
    {
        return GetField<int>(this, ActiveComponentCountOffset);
    }

    int GetPrimaryComponentCount() const
    {
        return GetField<int>(this, PrimaryComponentCountOffset);
    }

    VehicleAudioState*& GetState()
    {
        return GetField<VehicleAudioState*>(this, StateOffset);
    }

    VehicleAudioState* GetState() const
    {
        return GetField<VehicleAudioState*>(this, StateOffset);
    }

    std::uint8_t GetActive() const
    {
        return GetField<std::uint8_t>(this, ActiveOffset);
    }

    float GetAudioFrameSeconds() const
    {
        return GetField<float>(this, AudioFrameSecondsOffset);
    }
};
} // namespace NFSMWSDK::MW05
