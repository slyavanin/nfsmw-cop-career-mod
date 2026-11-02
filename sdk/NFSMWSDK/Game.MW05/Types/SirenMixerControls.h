#pragma once

#include <NFSMWSDK/Game.MW05/Types.h>

#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05
{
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
} // namespace NFSMWSDK::MW05
