#pragma once

#include <NFSMWSDK/Game.MW05/Types.h>
#include <NFSMWSDK/Game.MW05/Types/CARSFX_Component.h>
#include <NFSMWSDK/Game.MW05/Types/SirenMixerControls.h>
#include <NFSMWSDK/Game.MW05/Types/AudioVoice.h>

#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05
{
class CARSFX_Container;

class CARSFX_Siren : public CARSFX_Component
{
public:
    static bool IsInstance(const CARSFX_Component* component);
    // Invoke the recovered native initialization slot after mixer assignment.
    bool Initialize();
    bool UpdateSound();

    static constexpr std::size_t ActiveOffset = 0x08u;
    static constexpr std::size_t PrimaryMixerOffset = 0x0Cu;
    static constexpr std::size_t ActiveMixerOffset = 0x10u;
    static constexpr std::size_t OwnerOffset = 0x14u;
    static constexpr std::size_t ActiveOwnerOffset = 0x18u;
    static constexpr std::size_t VoiceOffset = 0x28u;
    static constexpr std::size_t ModeChangeTimerOffset = 0x2Cu;
    static constexpr std::size_t CachedModeOffset = 0x38u;
    static constexpr std::size_t PreviousModeOffset = 0x3Cu;

    static constexpr std::size_t Size = 0x40u;
    static constexpr int ComponentBit = 17;

    std::uint8_t& GetActive()
    {
        return GetField<std::uint8_t>(this, ActiveOffset);
    }

    std::uint8_t GetActive() const
    {
        return GetField<std::uint8_t>(this, ActiveOffset);
    }

    SirenMixerControls*& GetPrimaryMixer()
    {
        return GetField<SirenMixerControls*>(this, PrimaryMixerOffset);
    }

    SirenMixerControls* GetPrimaryMixer() const
    {
        return GetField<SirenMixerControls*>(this, PrimaryMixerOffset);
    }

    SirenMixerControls*& GetActiveMixer()
    {
        return GetField<SirenMixerControls*>(this, ActiveMixerOffset);
    }

    SirenMixerControls* GetActiveMixer() const
    {
        return GetField<SirenMixerControls*>(this, ActiveMixerOffset);
    }

    CARSFX_Container*& GetOwner()
    {
        return GetField<CARSFX_Container*>(this, OwnerOffset);
    }

    CARSFX_Container* GetOwner() const
    {
        return GetField<CARSFX_Container*>(this, OwnerOffset);
    }

    CARSFX_Container*& GetActiveOwner()
    {
        return GetField<CARSFX_Container*>(this, ActiveOwnerOffset);
    }

    CARSFX_Container* GetActiveOwner() const
    {
        return GetField<CARSFX_Container*>(this, ActiveOwnerOffset);
    }

    AudioVoice*& GetVoice()
    {
        return GetField<AudioVoice*>(this, VoiceOffset);
    }

    AudioVoice* GetVoice() const
    {
        return GetField<AudioVoice*>(this, VoiceOffset);
    }

    float& GetModeChangeTimer()
    {
        return GetField<float>(this, ModeChangeTimerOffset);
    }

    int& GetCachedMode()
    {
        return GetField<int>(this, CachedModeOffset);
    }

    int GetCachedMode() const
    {
        return GetField<int>(this, CachedModeOffset);
    }

    int& GetPreviousMode()
    {
        return GetField<int>(this, PreviousModeOffset);
    }
};
} // namespace NFSMWSDK::MW05
