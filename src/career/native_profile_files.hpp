#pragma once
#include "career/career_constants.hpp"
#include <array>
#include <windows.h>

namespace cpa::career
{
// Tracks native file handles and observed paths without owning career progress.
// Uses the profile's existing lock so hook/activation ordering stays unchanged.
class NativeProfileFiles final
{
public:
    struct STrackedFile
    {
        HANDLE hFile = INVALID_HANDLE_VALUE;
        DWORD nDesiredAccess = 0u;
        char szPath[MAX_PATH]{};
    };
    explicit NativeProfileFiles(
        CRITICAL_SECTION& lock) :
        m_lock(lock)
    {
    }
    NativeProfileFiles(const NativeProfileFiles&) = delete;
    NativeProfileFiles& operator=(const NativeProfileFiles&) = delete;
    static const char* FileName(const char* path);
    static bool IsNativeProfilePath(const char* path);
    void TrackFile(HANDLE hFile, const char* szPath, DWORD nDesiredAccess);
    bool TakeTrackedFile(HANDLE hFile, STrackedFile& tracked);
    void RememberNativeProfilePath(const char* szNativePath);
    bool FindObservedProfilePath(const char* szProfileName, char* szNativePath, std::size_t nNativePathSize) const;
    static bool DiscoverNativeProfilePath(const char* szProfileName, char* szNativePath, std::size_t nNativePathSize);

private:
    CRITICAL_SECTION& m_lock;
    std::array<STrackedFile, kMaximumTrackedProfileFiles> m_trackedFiles{};
    std::array<std::array<char, MAX_PATH>, kMaximumTrackedProfileFiles> m_observedProfilePaths{};
};
} // namespace cpa::career
