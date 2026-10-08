#pragma once

#include <cstddef>
#include <cstdint>

#include "platform/mw05/types.hpp"

namespace game
{
template <typename T>
T& GetField(void* object, std::size_t offset)
{
    return *reinterpret_cast<T*>(static_cast<std::uint8_t*>(object) + offset);
}

template <typename T>
const T& GetField(const void* object, std::size_t offset)
{
    return *reinterpret_cast<const T*>(static_cast<const std::uint8_t*>(object) + offset);
}

class PhysicsVehicle
{
public:
    static constexpr std::size_t SimableOffset = 0x34u;

    static constexpr std::size_t MinimumReadableSize = 0x38u;

    NFSPluginSDK::MW05::ISimable*& GetSimable()
    {
        return GetField<NFSPluginSDK::MW05::ISimable*>(this, SimableOffset);
    }

    NFSPluginSDK::MW05::ISimable* GetSimable() const
    {
        return GetField<NFSPluginSDK::MW05::ISimable*>(this, SimableOffset);
    }
};

class SimulationClock
{
public:
    // Borrowed current clock; resolve again after world transitions.
    static SimulationClock* Get();

    static constexpr std::size_t FrameSecondsOffset = 0x18u;
    static constexpr std::size_t ScaledFrameSecondsOffset = 0x1Cu;
    static constexpr std::size_t TimeScaleOffset = 0x24u;

    static constexpr std::size_t MinimumReadableSize = 0x28u;

    float GetFrameSeconds() const
    {
        return GetField<float>(this, FrameSecondsOffset);
    }

    float GetScaledFrameSeconds() const
    {
        return GetField<float>(this, ScaledFrameSecondsOffset);
    }

    float GetTimeScale() const
    {
        return GetField<float>(this, TimeScaleOffset);
    }
};

class VehicleAudioState
{
public:
    static constexpr std::size_t SirenModeOffset = 0x1F4u;
    static constexpr std::size_t TypeOffset = 0x228u;
    static constexpr std::size_t EnabledOffset = 0x22Du;

    static constexpr std::size_t MinimumReadableSize = 0x22Eu;

    int& GetSirenMode()
    {
        return GetField<int>(this, SirenModeOffset);
    }

    int GetSirenMode() const
    {
        return GetField<int>(this, SirenModeOffset);
    }

    int GetType() const
    {
        return GetField<int>(this, TypeOffset);
    }

    std::uint8_t GetEnabled() const
    {
        return GetField<std::uint8_t>(this, EnabledOffset);
    }
};

class VehicleAudioSnapshot
{
public:
    static constexpr std::size_t SirenModeOffset = 0x2Cu;

    static constexpr std::size_t MinimumReadableSize = 0x30u;

    // Written by the native vehicle update at 0x0069467F and later copied
    // into VehicleAudioState::SirenMode by the frame commit at 0x004B181F.
    int& GetSirenMode()
    {
        return GetField<int>(this, SirenModeOffset);
    }

    int GetSirenMode() const
    {
        return GetField<int>(this, SirenModeOffset);
    }
};

class ActiveVehicleAudioComponent
{
public:
    static constexpr std::size_t VehicleOffset = 0x08u;
    static constexpr std::size_t StateOffset = 0x14u;

    static constexpr std::size_t MinimumReadableSize = 0x18u;

    PhysicsVehicle* GetVehicle() const
    {
        return GetField<PhysicsVehicle*>(this, VehicleOffset);
    }

    VehicleAudioState* GetState() const
    {
        return GetField<VehicleAudioState*>(this, StateOffset);
    }
};

class CARSFX_Context
{
public:
    static constexpr std::size_t MinimumReadableSize = 0x10u;
    static constexpr std::size_t OwnerTypeOffset = 0x0Cu;

    int GetOwnerType() const
    {
        return GetField<int>(this, OwnerTypeOffset);
    }
};

// Native CARSFX objects are borrowed from the game; never allocate these
// partial declarations with C++ new or destroy them with delete.
class CARSFX_Component
{
public:
    static constexpr std::size_t NextOffset = 0x04u;
    static constexpr std::size_t KeyOffset = 0x20u;

    void*& GetNext()
    {
        return GetField<void*>(this, NextOffset);
    }

    void* GetNext() const
    {
        return GetField<void*>(this, NextOffset);
    }

    std::uint32_t& GetKey()
    {
        return GetField<std::uint32_t>(this, KeyOffset);
    }

    std::uint32_t GetKey() const
    {
        return GetField<std::uint32_t>(this, KeyOffset);
    }
};

// The 0x40-byte control block consumed by CARSFX_Siren::UpdateSound.
//
// These fields are control inputs, not AudioVoice output levels. In the
// supported executable UpdateSound maps them as follows:
//   word 0 high -> AudioVoice +0x04
//   word 0 low  -> AudioVoice +0x0C (when the AudioManager gate is enabled)
//   word 1 high -> pitch conversion -> AudioVoice +0x08
//   word 2 low  -> AudioVoice +0x24
// Spatial attenuation at AudioVoice +0x10 is calculated independently.
class SirenMixerControls
{
public:
    static constexpr unsigned PackedHalfShift = 16u;
    static constexpr std::uint32_t VoiceControlMask = 0x7FFFu;
    static constexpr std::uint32_t PackedHalfMask = 0xFFFFu;
    static constexpr std::uint32_t PreserveAuxiliaryMask = 0xFFFF8000u;
    static constexpr int MaximumVolumePercent = 100;
    static constexpr unsigned VolumeRoundingBias = 50u;
    static constexpr std::size_t Size = 0x40u;

    std::uint32_t& GetPackedVoiceControls()
    {
        return words_[0];
    }

    std::uint32_t& GetPackedPitchControl()
    {
        return words_[1];
    }

    std::uint32_t& GetPackedAuxiliaryControl()
    {
        return words_[2];
    }

    const std::uint32_t& GetPackedVoiceControls() const
    {
        return words_[0];
    }

    const std::uint32_t& GetPackedPitchControl() const
    {
        return words_[1];
    }

    const std::uint32_t& GetPackedAuxiliaryControl() const
    {
        return words_[2];
    }

    std::uint16_t GetPrimaryVoiceControl() const
    {
        return static_cast<std::uint16_t>((GetPackedVoiceControls() >> PackedHalfShift) & VoiceControlMask);
    }

    std::uint16_t GetSecondaryVoiceControl() const
    {
        return static_cast<std::uint16_t>(GetPackedVoiceControls() & PackedHalfMask);
    }

    std::uint16_t GetAuxiliaryVoiceControl() const
    {
        return static_cast<std::uint16_t>(GetPackedAuxiliaryControl() & VoiceControlMask);
    }

    int GetPitchCents() const
    {
        return static_cast<std::int16_t>(GetPackedPitchControl() >> PackedHalfShift);
    }

    void SetPitchCents(int cents)
    {
        if (cents < INT16_MIN)
        {
            cents = INT16_MIN;
        }
        if (cents > INT16_MAX)
        {
            cents = INT16_MAX;
        }
        const auto encoded = static_cast<std::uint16_t>(static_cast<std::int16_t>(cents));
        GetPackedPitchControl() = (GetPackedPitchControl() & PackedHalfMask) | (
                                   static_cast<std::uint32_t>(encoded) << PackedHalfShift);
    }

    void SetSirenVolumePercent(int percent)
    {
        if (percent < 0)
        {
            percent = 0;
        }
        if (percent > MaximumVolumePercent)
        {
            percent = MaximumVolumePercent;
        }

        // PlayerCar receives the default CARSFX fallback mixer. Disassembly
        // proves that the high half of word 0 feeds AudioVoice +0x04. The
        // previously loaded lower-only build left that control at zero and
        // produced no audible player siren. Drive this one control and keep
        // the other two voice controls clear; their content semantics are not
        // inferred from the SIREN/SIREN_BED input names.
        const auto control = (VoiceControlMask * static_cast<unsigned>(percent) + VolumeRoundingBias) /
                             MaximumVolumePercent;
        GetPackedVoiceControls() = control << PackedHalfShift;
        GetPackedAuxiliaryControl() &= PreserveAuxiliaryMask;
    }

    void SetMuted()
    {
        GetPackedVoiceControls() = 0;
        GetPackedAuxiliaryControl() &= PreserveAuxiliaryMask;
    }

private:
    std::uint32_t words_[Size / sizeof(std::uint32_t)]{};
};

static_assert(sizeof(SirenMixerControls) == SirenMixerControls::Size);

class AudioVoice
{
public:
    static constexpr std::size_t HandleOffset = 0x00u;
    static constexpr std::size_t PrimaryControlOffset = 0x04u;
    static constexpr std::size_t PitchOffset = 0x08u;
    static constexpr std::size_t SecondaryControlOffset = 0x0Cu;
    static constexpr std::size_t DistanceAttenuationOffset = 0x10u;
    static constexpr std::size_t SirenModeOffset = 0x14u;
    static constexpr std::size_t EventIdOffset = 0x18u;
    static constexpr std::size_t ReferenceLevelOffset = 0x20u;
    static constexpr std::size_t AuxiliaryControlOffset = 0x24u;

    static constexpr std::size_t Size = 0x28u;

    void* Handle() const
    {
        return GetField<void*>(this, HandleOffset);
    }

    std::uint32_t GetPrimaryControl() const
    {
        return GetField<std::uint32_t>(this, PrimaryControlOffset);
    }

    std::int32_t GetPitch() const
    {
        return GetField<std::int32_t>(this, PitchOffset);
    }

    std::uint32_t GetSecondaryControl() const
    {
        return GetField<std::uint32_t>(this, SecondaryControlOffset);
    }

    std::uint32_t GetDistanceAttenuation() const
    {
        return GetField<std::uint32_t>(this, DistanceAttenuationOffset);
    }

    int GetSirenMode() const
    {
        return GetField<int>(this, SirenModeOffset);
    }

    std::uint32_t GetEventId() const
    {
        return GetField<std::uint32_t>(this, EventIdOffset);
    }

    std::uint32_t GetReferenceLevel() const
    {
        return GetField<std::uint32_t>(this, ReferenceLevelOffset);
    }

    std::uint32_t GetAuxiliaryControl() const
    {
        return GetField<std::uint32_t>(this, AuxiliaryControlOffset);
    }
};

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
} // namespace game
