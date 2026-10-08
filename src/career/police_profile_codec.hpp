#pragma once

#include "career/police_career_profile.hpp"

namespace cpa::career
{
// Police sidecar format and historical migrations, independent of file I/O,
// hooks and CGame. Decode commits state only after all validation succeeds.
class PoliceProfileCodec final
{
public:
    static constexpr std::size_t EncodedSize = 1882 + 6 * PoliceCampaignCaseCount + 8 + 8 *
                                               CPoliceCareerProfile::kKnownFleetModelCount + 4;
    using Buffer = std::array<std::uint8_t, EncodedSize>;

    static bool IsSupportedSize(std::size_t size);
    static bool Decode(
        const void* data,
        std::size_t size,
        std::uint64_t nativeIdentity,
        std::uint32_t nativeFileSize,
        CPoliceCareerProfile::SState& state,
        const char*& migration
    );
    static bool Encode(
        std::uint64_t nativeIdentity,
        std::uint32_t nativeFileSize,
        const CPoliceCareerProfile::SState& state,
        Buffer& output
    );
    static std::uint32_t CalculateChecksum(const void* data, std::size_t size);
};
} // namespace cpa::career
