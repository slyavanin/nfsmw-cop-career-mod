#pragma once

#include <cstddef>
#include <cstdint>

#include "platform/mw05/types.hpp"

namespace game
{
template <typename T>
T& Field(void* object, std::size_t offset)
{
    return *reinterpret_cast<T*>(static_cast<std::uint8_t*>(object) + offset);
}

template <typename T>
const T& Field(const void* object, std::size_t offset)
{
    return *reinterpret_cast<const T*>(static_cast<const std::uint8_t*>(object) + offset);
}

class PhysicsVehicle
{
public:
    static constexpr std::size_t SimableOffset = 0x34u;

    static constexpr std::size_t MinimumReadableSize = 0x38u;

    NFSPluginSDK::MW05::ISimable*& Simable()
    {
        return Field<NFSPluginSDK::MW05::ISimable*>(this, SimableOffset);
    }

    NFSPluginSDK::MW05::ISimable* Simable() const
    {
        return Field<NFSPluginSDK::MW05::ISimable*>(this, SimableOffset);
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

    float FrameSeconds() const
    {
        return Field<float>(this, FrameSecondsOffset);
    }

    float ScaledFrameSeconds() const
    {
        return Field<float>(this, ScaledFrameSecondsOffset);
    }

    float TimeScale() const
    {
        return Field<float>(this, TimeScaleOffset);
    }
};

class VehicleAudioState
{
public:
    static constexpr std::size_t SirenModeOffset = 0x1F4u;
    static constexpr std::size_t TypeOffset = 0x228u;
    static constexpr std::size_t EnabledOffset = 0x22Du;

    static constexpr std::size_t MinimumReadableSize = 0x22Eu;

    int& SirenMode()
    {
        return Field<int>(this, SirenModeOffset);
    }

    int SirenMode() const
    {
        return Field<int>(this, SirenModeOffset);
    }

    int Type() const
    {
        return Field<int>(this, TypeOffset);
    }

    std::uint8_t Enabled() const
    {
        return Field<std::uint8_t>(this, EnabledOffset);
    }
};

class VehicleAudioSnapshot
{
public:
    static constexpr std::size_t SirenModeOffset = 0x2Cu;

    static constexpr std::size_t MinimumReadableSize = 0x30u;

    // Written by the native vehicle update at 0x0069467F and later copied
    // into VehicleAudioState::SirenMode by the frame commit at 0x004B181F.
    int& SirenMode()
    {
        return Field<int>(this, SirenModeOffset);
    }

    int SirenMode() const
    {
        return Field<int>(this, SirenModeOffset);
    }
};

class ActiveVehicleAudioComponent
{
public:
    static constexpr std::size_t VehicleOffset = 0x08u;
    static constexpr std::size_t StateOffset = 0x14u;

    static constexpr std::size_t MinimumReadableSize = 0x18u;

    PhysicsVehicle* Vehicle() const
    {
        return Field<PhysicsVehicle*>(this, VehicleOffset);
    }

    VehicleAudioState* State() const
    {
        return Field<VehicleAudioState*>(this, StateOffset);
    }
};

class CARSFX_Context
{
public:
    static constexpr std::size_t MinimumReadableSize = 0x10u;
    static constexpr std::size_t OwnerTypeOffset = 0x0Cu;

    int OwnerType() const
    {
        return Field<int>(this, OwnerTypeOffset);
    }
};

// Native CARSFX objects are borrowed from the game; never allocate these
// partial declarations with C++ new or destroy them with delete.
class CARSFX_Component
{
public:
    static constexpr std::size_t NextOffset = 0x04u;
    static constexpr std::size_t KeyOffset = 0x20u;

    void*& Next()
    {
        return Field<void*>(this, NextOffset);
    }

    void* Next() const
    {
        return Field<void*>(this, NextOffset);
    }

    std::uint32_t& Key()
    {
        return Field<std::uint32_t>(this, KeyOffset);
    }

    std::uint32_t Key() const
    {
        return Field<std::uint32_t>(this, KeyOffset);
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

    std::uint32_t& PackedVoiceControls()
    {
        return words_[0];
    }

    std::uint32_t& PackedPitchControl()
    {
        return words_[1];
    }

    std::uint32_t& PackedAuxiliaryControl()
    {
        return words_[2];
    }

    const std::uint32_t& PackedVoiceControls() const
    {
        return words_[0];
    }

    const std::uint32_t& PackedPitchControl() const
    {
        return words_[1];
    }

    const std::uint32_t& PackedAuxiliaryControl() const
    {
        return words_[2];
    }

    std::uint16_t PrimaryVoiceControl() const
    {
        return static_cast<std::uint16_t>((PackedVoiceControls() >> PackedHalfShift) & VoiceControlMask);
    }

    std::uint16_t SecondaryVoiceControl() const
    {
        return static_cast<std::uint16_t>(PackedVoiceControls() & PackedHalfMask);
    }

    std::uint16_t AuxiliaryVoiceControl() const
    {
        return static_cast<std::uint16_t>(PackedAuxiliaryControl() & VoiceControlMask);
    }

    int PitchCents() const
    {
        return static_cast<std::int16_t>(PackedPitchControl() >> PackedHalfShift);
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
        PackedPitchControl() = (PackedPitchControl() & PackedHalfMask) | (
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
        PackedVoiceControls() = control << PackedHalfShift;
        PackedAuxiliaryControl() &= PreserveAuxiliaryMask;
    }

    void SetMuted()
    {
        PackedVoiceControls() = 0;
        PackedAuxiliaryControl() &= PreserveAuxiliaryMask;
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
        return Field<void*>(this, HandleOffset);
    }

    std::uint32_t PrimaryControl() const
    {
        return Field<std::uint32_t>(this, PrimaryControlOffset);
    }

    std::int32_t Pitch() const
    {
        return Field<std::int32_t>(this, PitchOffset);
    }

    std::uint32_t SecondaryControl() const
    {
        return Field<std::uint32_t>(this, SecondaryControlOffset);
    }

    std::uint32_t DistanceAttenuation() const
    {
        return Field<std::uint32_t>(this, DistanceAttenuationOffset);
    }

    int SirenMode() const
    {
        return Field<int>(this, SirenModeOffset);
    }

    std::uint32_t EventId() const
    {
        return Field<std::uint32_t>(this, EventIdOffset);
    }

    std::uint32_t ReferenceLevel() const
    {
        return Field<std::uint32_t>(this, ReferenceLevelOffset);
    }

    std::uint32_t AuxiliaryControl() const
    {
        return Field<std::uint32_t>(this, AuxiliaryControlOffset);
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

    std::uint8_t& Active()
    {
        return Field<std::uint8_t>(this, ActiveOffset);
    }

    std::uint8_t Active() const
    {
        return Field<std::uint8_t>(this, ActiveOffset);
    }

    SirenMixerControls*& PrimaryMixer()
    {
        return Field<SirenMixerControls*>(this, PrimaryMixerOffset);
    }

    SirenMixerControls* PrimaryMixer() const
    {
        return Field<SirenMixerControls*>(this, PrimaryMixerOffset);
    }

    SirenMixerControls*& ActiveMixer()
    {
        return Field<SirenMixerControls*>(this, ActiveMixerOffset);
    }

    SirenMixerControls* ActiveMixer() const
    {
        return Field<SirenMixerControls*>(this, ActiveMixerOffset);
    }

    CARSFX_Container*& Owner()
    {
        return Field<CARSFX_Container*>(this, OwnerOffset);
    }

    CARSFX_Container* Owner() const
    {
        return Field<CARSFX_Container*>(this, OwnerOffset);
    }

    CARSFX_Container*& ActiveOwner()
    {
        return Field<CARSFX_Container*>(this, ActiveOwnerOffset);
    }

    CARSFX_Container* ActiveOwner() const
    {
        return Field<CARSFX_Container*>(this, ActiveOwnerOffset);
    }

    AudioVoice*& Voice()
    {
        return Field<AudioVoice*>(this, VoiceOffset);
    }

    AudioVoice* Voice() const
    {
        return Field<AudioVoice*>(this, VoiceOffset);
    }

    float& ModeChangeTimer()
    {
        return Field<float>(this, ModeChangeTimerOffset);
    }

    int& CachedMode()
    {
        return Field<int>(this, CachedModeOffset);
    }

    int CachedMode() const
    {
        return Field<int>(this, CachedModeOffset);
    }

    int& PreviousMode()
    {
        return Field<int>(this, PreviousModeOffset);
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

    CARSFX_Context* Context() const
    {
        return Field<CARSFX_Context*>(this, ContextOffset);
    }

    int Channel() const
    {
        return Field<int>(this, ChannelOffset);
    }

    int OwnerType() const
    {
        return Field<int>(this, OwnerTypeOffset);
    }

    CARSFX_Component*& PrimaryComponents()
    {
        return Field<CARSFX_Component*>(this, PrimaryComponentsOffset);
    }

    CARSFX_Component* PrimaryComponents() const
    {
        return Field<CARSFX_Component*>(this, PrimaryComponentsOffset);
    }

    CARSFX_Component*& ActiveComponents()
    {
        return Field<CARSFX_Component*>(this, ActiveComponentsOffset);
    }

    CARSFX_Component* ActiveComponents() const
    {
        return Field<CARSFX_Component*>(this, ActiveComponentsOffset);
    }

    int& ActiveComponentCount()
    {
        return Field<int>(this, ActiveComponentCountOffset);
    }

    int ActiveComponentCount() const
    {
        return Field<int>(this, ActiveComponentCountOffset);
    }

    int PrimaryComponentCount() const
    {
        return Field<int>(this, PrimaryComponentCountOffset);
    }

    VehicleAudioState*& State()
    {
        return Field<VehicleAudioState*>(this, StateOffset);
    }

    VehicleAudioState* State() const
    {
        return Field<VehicleAudioState*>(this, StateOffset);
    }

    std::uint8_t Active() const
    {
        return Field<std::uint8_t>(this, ActiveOffset);
    }

    float AudioFrameSeconds() const
    {
        return Field<float>(this, AudioFrameSecondsOffset);
    }
};
} // namespace game
