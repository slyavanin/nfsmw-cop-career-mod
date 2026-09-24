#pragma once
#include "career/police_career_profile.hpp"

namespace cpa::career
{
// Storage has no ownership of the active profile and never notifies listeners.
class PoliceProfileStorage final
{
    using SNativeFingerprint = CPoliceCareerProfile::SNativeFingerprint;
    using SState = CPoliceCareerProfile::SState;

public:
    static bool BuildSidecarPath(const char* nativePath, char* sidecarPath, std::size_t capacity);
    static bool ReadSidecar(
        const char* nativePath,
        const SNativeFingerprint& fingerprint,
        SState& state,
        CPoliceCareerProfile::TLog log
    );
    static bool WriteSidecar(const char* nativePath, const SNativeFingerprint& fingerprint, const SState& state);
    static bool FingerprintNativeFile(const char* nativePath, SNativeFingerprint& fingerprint);
};
} // namespace cpa::career
