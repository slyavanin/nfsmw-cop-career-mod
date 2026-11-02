#pragma once

#include <NFSMWSDK/Game.MW05/Types.h>
#include <NFSMWSDK/Game.MW05/Types/SirenMixerControls.h>

#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05
{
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
} // namespace NFSMWSDK::MW05
