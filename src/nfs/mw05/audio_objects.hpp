#pragma once

#include <cstddef>
#include <cstdint>

namespace game {

template <typename T>
T& Field(void* object, std::size_t offset) {
    return *reinterpret_cast<T*>(
        static_cast<std::uint8_t*>(object) + offset);
}

template <typename T>
const T& Field(const void* object, std::size_t offset) {
    return *reinterpret_cast<const T*>(
        static_cast<const std::uint8_t*>(object) + offset);
}

class PhysicsVehicle {
public:
    static constexpr std::size_t MinimumReadableSize = 0x38u;

    void*& Simable() { return Field<void*>(this, 0x34u); }
    void* Simable() const { return Field<void*>(this, 0x34u); }
};

class SimulationClock {
public:
    static constexpr std::size_t MinimumReadableSize = 0x28u;

    float FrameSeconds() const {
        return Field<float>(this, 0x18u);
    }
    float ScaledFrameSeconds() const {
        return Field<float>(this, 0x1Cu);
    }
    float TimeScale() const {
        return Field<float>(this, 0x24u);
    }
};

class VehicleAudioState {
public:
    static constexpr std::size_t MinimumReadableSize = 0x22Eu;

    int& SirenMode() { return Field<int>(this, 0x1F4u); }
    int SirenMode() const { return Field<int>(this, 0x1F4u); }
    int Type() const { return Field<int>(this, 0x228u); }
    std::uint8_t Enabled() const { return Field<std::uint8_t>(this, 0x22Du); }
};

class VehicleAudioSnapshot {
public:
    static constexpr std::size_t MinimumReadableSize = 0x30u;

    // Written by the native vehicle update at 0x0069467F and later copied
    // into VehicleAudioState::SirenMode by the frame commit at 0x004B181F.
    int& SirenMode() { return Field<int>(this, 0x2Cu); }
    int SirenMode() const { return Field<int>(this, 0x2Cu); }
};

class ActiveVehicleAudioComponent {
public:
    static constexpr std::size_t MinimumReadableSize = 0x18u;

    PhysicsVehicle* Vehicle() const {
        return Field<PhysicsVehicle*>(this, 0x08u);
    }
    VehicleAudioState* State() const {
        return Field<VehicleAudioState*>(this, 0x14u);
    }
};

class CarSfxContext {
public:
    int OwnerType() const { return Field<int>(this, 0x0Cu); }
};

class CarSfxComponent {
public:
    void*& Next() { return Field<void*>(this, 0x04u); }
    void* Next() const { return Field<void*>(this, 0x04u); }
    std::uint32_t& Key() { return Field<std::uint32_t>(this, 0x20u); }
    std::uint32_t Key() const { return Field<std::uint32_t>(this, 0x20u); }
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
class SirenMixerControls {
public:
    static constexpr std::size_t Size = 0x40u;

    std::uint32_t& PackedVoiceControls() { return words_[0]; }
    std::uint32_t& PackedPitchControl() { return words_[1]; }
    std::uint32_t& PackedAuxiliaryControl() { return words_[2]; }

    const std::uint32_t& PackedVoiceControls() const { return words_[0]; }
    const std::uint32_t& PackedPitchControl() const { return words_[1]; }
    const std::uint32_t& PackedAuxiliaryControl() const {
        return words_[2];
    }

    std::uint16_t PrimaryVoiceControl() const {
        return static_cast<std::uint16_t>(
            (PackedVoiceControls() >> 16u) & 0x7FFFu);
    }
    std::uint16_t SecondaryVoiceControl() const {
        return static_cast<std::uint16_t>(
            PackedVoiceControls() & 0xFFFFu);
    }
    std::uint16_t AuxiliaryVoiceControl() const {
        return static_cast<std::uint16_t>(
            PackedAuxiliaryControl() & 0x7FFFu);
    }

    int PitchCents() const {
        return static_cast<std::int16_t>(
            PackedPitchControl() >> 16u);
    }
    void SetPitchCents(int cents) {
        if (cents < INT16_MIN) cents = INT16_MIN;
        if (cents > INT16_MAX) cents = INT16_MAX;
        const auto encoded = static_cast<std::uint16_t>(
            static_cast<std::int16_t>(cents));
        PackedPitchControl() =
            (PackedPitchControl() & 0x0000FFFFu) |
            (static_cast<std::uint32_t>(encoded) << 16u);
    }
    void SetSirenVolumePercent(int percent) {
        if (percent < 0) percent = 0;
        if (percent > 100) percent = 100;

        // PlayerCar receives the default CARSFX fallback mixer. Disassembly
        // proves that the high half of word 0 feeds AudioVoice +0x04. The
        // previously loaded lower-only build left that control at zero and
        // produced no audible player siren. Drive this one control and keep
        // the other two voice controls clear; their content semantics are not
        // inferred from the SIREN/SIREN_BED input names.
        const auto control = static_cast<std::uint32_t>(
            (0x7FFFu * static_cast<unsigned>(percent) + 50u) /
            100u);
        PackedVoiceControls() = control << 16u;
        PackedAuxiliaryControl() &= 0xFFFF8000u;
    }
    void SetMuted() {
        PackedVoiceControls() = 0;
        PackedAuxiliaryControl() &= 0xFFFF8000u;
    }

private:
    std::uint32_t words_[Size / sizeof(std::uint32_t)]{};
};

static_assert(
    sizeof(SirenMixerControls) == SirenMixerControls::Size);

class AudioVoice {
public:
    static constexpr std::size_t Size = 0x28u;

    void* Handle() const { return Field<void*>(this, 0x00u); }
    std::uint32_t PrimaryControl() const {
        return Field<std::uint32_t>(this, 0x04u);
    }
    std::int32_t Pitch() const {
        return Field<std::int32_t>(this, 0x08u);
    }
    std::uint32_t SecondaryControl() const {
        return Field<std::uint32_t>(this, 0x0Cu);
    }
    std::uint32_t DistanceAttenuation() const {
        return Field<std::uint32_t>(this, 0x10u);
    }
    int SirenMode() const { return Field<int>(this, 0x14u); }
    std::uint32_t EventId() const {
        return Field<std::uint32_t>(this, 0x18u);
    }
    std::uint32_t ReferenceLevel() const {
        return Field<std::uint32_t>(this, 0x20u);
    }
    std::uint32_t AuxiliaryControl() const {
        return Field<std::uint32_t>(this, 0x24u);
    }
};

class CarSfxContainer;

class CarSfxSiren : public CarSfxComponent {
public:
    static constexpr std::size_t Size = 0x40u;
    static constexpr int ComponentBit = 17;

    std::uint8_t& Active() { return Field<std::uint8_t>(this, 0x08u); }
    std::uint8_t Active() const {
        return Field<std::uint8_t>(this, 0x08u);
    }
    SirenMixerControls*& PrimaryMixer() {
        return Field<SirenMixerControls*>(this, 0x0Cu);
    }
    SirenMixerControls* PrimaryMixer() const {
        return Field<SirenMixerControls*>(this, 0x0Cu);
    }
    SirenMixerControls*& ActiveMixer() {
        return Field<SirenMixerControls*>(this, 0x10u);
    }
    SirenMixerControls* ActiveMixer() const {
        return Field<SirenMixerControls*>(this, 0x10u);
    }
    CarSfxContainer*& Owner() {
        return Field<CarSfxContainer*>(this, 0x14u);
    }
    CarSfxContainer* Owner() const {
        return Field<CarSfxContainer*>(this, 0x14u);
    }
    CarSfxContainer*& ActiveOwner() {
        return Field<CarSfxContainer*>(this, 0x18u);
    }
    CarSfxContainer* ActiveOwner() const {
        return Field<CarSfxContainer*>(this, 0x18u);
    }
    AudioVoice*& Voice() { return Field<AudioVoice*>(this, 0x28u); }
    AudioVoice* Voice() const { return Field<AudioVoice*>(this, 0x28u); }
    float& ModeChangeTimer() { return Field<float>(this, 0x2Cu); }
    int& CachedMode() { return Field<int>(this, 0x38u); }
    int CachedMode() const { return Field<int>(this, 0x38u); }
    int& PreviousMode() { return Field<int>(this, 0x3Cu); }
};

class CarSfxContainer {
public:
    static constexpr std::size_t MinimumReadableSize = 0x44u;

    CarSfxContext* Context() const {
        return Field<CarSfxContext*>(this, 0x0Cu);
    }
    int Channel() const { return Field<int>(this, 0x10u); }
    int OwnerType() const { return Field<int>(this, 0x14u); }
    CarSfxComponent*& PrimaryComponents() {
        return Field<CarSfxComponent*>(this, 0x20u);
    }
    CarSfxComponent* PrimaryComponents() const {
        return Field<CarSfxComponent*>(this, 0x20u);
    }
    CarSfxComponent*& ActiveComponents() {
        return Field<CarSfxComponent*>(this, 0x24u);
    }
    CarSfxComponent* ActiveComponents() const {
        return Field<CarSfxComponent*>(this, 0x24u);
    }
    int& ActiveComponentCount() { return Field<int>(this, 0x2Cu); }
    int ActiveComponentCount() const { return Field<int>(this, 0x2Cu); }
    int PrimaryComponentCount() const { return Field<int>(this, 0x30u); }
    VehicleAudioState*& State() {
        return Field<VehicleAudioState*>(this, 0x34u);
    }
    VehicleAudioState* State() const {
        return Field<VehicleAudioState*>(this, 0x34u);
    }
    std::uint8_t Active() const {
        return Field<std::uint8_t>(this, 0x38u);
    }
    float AudioFrameSeconds() const {
        return Field<float>(this, 0x40u);
    }
};

}  // namespace game
