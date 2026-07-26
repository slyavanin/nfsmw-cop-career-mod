#pragma once

#include <cstddef>
#include <cstdint>

namespace game {

// Preferred-image addresses for the supported speed.exe build. Callers must
// pass these through Rebase() before dereferencing them.
namespace address {
inline constexpr std::uintptr_t PreferredImageBase = 0x00400000u;

namespace function {
inline constexpr std::uintptr_t SetAiCopPursuitGoal = 0x0042AB80u;
inline constexpr std::uintptr_t AcquirePursuitTarget = 0x00423860u;
inline constexpr std::uintptr_t ClearPursuitTarget = 0x00409E60u;
inline constexpr std::uintptr_t FindInterface = 0x005D59F0u;
inline constexpr std::uintptr_t GetPlayerGameElement = 0x00612370u;
inline constexpr std::uintptr_t GetRacerGameElement = 0x0060DB60u;
inline constexpr std::uintptr_t HudWidgetArrayTick = 0x0058CA30u;
inline constexpr std::uintptr_t BuildVehicleAudioSnapshot = 0x006E9E40u;
inline constexpr std::uintptr_t BindCarSfxSiren = 0x004DEE80u;
inline constexpr std::uintptr_t CreateCarSfxSiren = 0x004F8750u;
inline constexpr std::uintptr_t InitializeCarSfxContainer = 0x004F4AC0u;
inline constexpr std::uintptr_t AssignDefaultCarSfxMixers = 0x004D9010u;
inline constexpr std::uintptr_t SetSoundControlFlag = 0x004B9080u;
inline constexpr std::uintptr_t EnableTrackBarriers = 0x005E3020u;
inline constexpr std::uintptr_t DisableTrackBarriers = 0x005E3030u;
inline constexpr std::uintptr_t SetUiNodeFromString = 0x005157E0u;
inline constexpr std::uintptr_t GenericMessageRequest = 0x00568030u;
inline constexpr std::uintptr_t ScriptSpawnCop = 0x0060A670u;
inline constexpr std::uintptr_t AddPursuitVehicle = 0x00439CF0u;
inline constexpr std::uintptr_t RemovePursuitVehicle = 0x0042E570u;
}  // namespace function

namespace callsite {
inline constexpr std::uintptr_t BuildVehicleAudioSnapshot = 0x004B166Fu;
}  // namespace callsite

namespace global {
inline constexpr std::uintptr_t RaceStatus = 0x0091E000u;
inline constexpr std::uintptr_t VehicleInterfaceHandle = 0x004040E0u;
inline constexpr std::uintptr_t ActiveVehicleAudioComponents = 0x00913E74u;
inline constexpr std::uintptr_t ActiveVehicleAudioComponentCount =
    0x00913E7Cu;
inline constexpr std::uintptr_t SoundControlFlags = 0x00911FE8u;
inline constexpr std::uintptr_t SimulationClock = 0x009885E0u;
}  // namespace global

namespace vtable {
inline constexpr std::uintptr_t HudWidgetArray = 0x008A2538u;
inline constexpr std::uintptr_t PlayerVehicle = 0x008AC06Cu;
inline constexpr std::uintptr_t CopVehicle = 0x008AC0B4u;
inline constexpr std::uintptr_t AiVehicle = 0x008AC0FCu;
inline constexpr std::uintptr_t CarSfxSiren = 0x00899954u;
inline constexpr std::uintptr_t AiCopCar = 0x00892560u;
inline constexpr std::uintptr_t AiHelicopter = 0x008920D8u;
inline constexpr std::uintptr_t AiPursuit = 0x008918D8u;
inline constexpr std::uintptr_t LeaderBoard = 0x008A237Cu;
inline constexpr std::uintptr_t GenericMessage = 0x008A209Cu;
inline constexpr std::uintptr_t GenericMessageInterface = 0x008A2088u;
inline constexpr std::uintptr_t BustedMeter = 0x008A2484u;
inline constexpr std::uintptr_t BustedMeterInterface = 0x008A248Cu;
}  // namespace vtable
}  // namespace address

namespace slot {
inline constexpr std::size_t VehicleAi = 43;
inline constexpr std::size_t AiPursuit = 41;
inline constexpr std::size_t PursuitTarget = 2;
inline constexpr std::size_t CarSfxBind = 5;
inline constexpr std::size_t LegacyGetTarget = 0x64u / sizeof(void*);
inline constexpr std::size_t AiVehicle = 2;
}  // namespace slot

namespace layout {
inline constexpr std::size_t RaceInfo = 0x18u;
inline constexpr std::size_t RaceInfoStride = 0x194u;
inline constexpr std::size_t RaceCount = 0x1958u;
inline constexpr std::size_t RacePlayMode = 0x1960u;
inline constexpr std::size_t RaceActivelyRacing = 0x198Au;
inline constexpr std::size_t PursuitTargetSimable = 0x1Cu;
inline constexpr std::size_t CopGoalVehicleDelta = 0x70Cu;
inline constexpr std::size_t HudGenericMessage = 0x2F0u;
inline constexpr std::size_t HudLeaderBoard = 0x2FCu;
inline constexpr std::size_t HudPursuitBoard = 0x300u;
inline constexpr std::size_t HudBustedMeter = 0x308u;
inline constexpr std::size_t HudGetAwayMeter = 0x324u;
inline constexpr std::size_t HudWidgetPointerExtent =
    HudGetAwayMeter + sizeof(void*);
inline constexpr std::size_t HudInterface = 0x30u;
inline constexpr std::size_t LeaderBoardTextNodes = 0x244u;
inline constexpr std::size_t LeaderBoardRowCount = 4u;
}  // namespace layout

namespace sound_control_flag {
inline constexpr std::uint32_t PauseMenu = 0x02u;
}  // namespace sound_control_flag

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

class MixerControls {
public:
    static constexpr std::size_t Size = 0x40u;

    std::uint32_t& PackedGain() { return words_[0]; }
    std::uint32_t& PackedPitch() { return words_[1]; }
    std::uint32_t& SpatialGain() { return words_[2]; }

    const std::uint32_t& PackedGain() const { return words_[0]; }
    const std::uint32_t& PackedPitch() const { return words_[1]; }
    const std::uint32_t& SpatialGain() const { return words_[2]; }

    int PitchCents() const {
        return static_cast<std::int16_t>(
            PackedPitch() >> 16u);
    }
    void SetPitchCents(int cents) {
        if (cents < INT16_MIN) cents = INT16_MIN;
        if (cents > INT16_MAX) cents = INT16_MAX;
        const auto encoded = static_cast<std::uint16_t>(
            static_cast<std::int16_t>(cents));
        PackedPitch() =
            (PackedPitch() & 0x0000FFFFu) |
            (static_cast<std::uint32_t>(encoded) << 16u);
    }
    void SetVolumePercent(int percent) {
        if (percent < 0) percent = 0;
        if (percent > 100) percent = 100;
        const auto gain = static_cast<std::uint32_t>(
            (0x7FFFu * static_cast<unsigned>(percent) + 50u) /
            100u);
        PackedGain() = gain | (gain << 16u);
        SpatialGain() =
            (SpatialGain() & 0xFFFF8000u) | gain;
    }
    void SetMuted() {
        PackedGain() = 0;
        SpatialGain() &= 0xFFFF8000u;
    }

private:
    std::uint32_t words_[Size / sizeof(std::uint32_t)]{};
};

static_assert(sizeof(MixerControls) == MixerControls::Size);

class AudioVoice {
public:
    static constexpr std::size_t Size = 0x28u;

    void* Handle() const { return Field<void*>(this, 0x00u); }
    std::uint32_t PrimaryGain() const {
        return Field<std::uint32_t>(this, 0x04u);
    }
    std::int32_t Pitch() const {
        return Field<std::int32_t>(this, 0x08u);
    }
    std::uint32_t SecondaryGain() const {
        return Field<std::uint32_t>(this, 0x0Cu);
    }
    std::uint32_t SpatialAttenuation() const {
        return Field<std::uint32_t>(this, 0x10u);
    }
    int SirenMode() const { return Field<int>(this, 0x14u); }
    std::uint32_t EventId() const {
        return Field<std::uint32_t>(this, 0x18u);
    }
    std::uint32_t FinalGain() const {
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
    MixerControls*& PrimaryMixer() {
        return Field<MixerControls*>(this, 0x0Cu);
    }
    MixerControls* PrimaryMixer() const {
        return Field<MixerControls*>(this, 0x0Cu);
    }
    MixerControls*& ActiveMixer() {
        return Field<MixerControls*>(this, 0x10u);
    }
    MixerControls* ActiveMixer() const {
        return Field<MixerControls*>(this, 0x10u);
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
