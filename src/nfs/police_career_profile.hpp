#pragma once

#include <windows.h>

#include <array>
#include <cstddef>
#include <cstdint>

namespace cpa::nfs
{

// Binds Police Career identity to the native NFSMW profile file. The stock
// save remains authoritative for CurrentBin, FEPlayerCarDB and customization;
// this versioned sidecar stores only mode identity and police-only counters.
class CPoliceCareerProfile final
{
public:
    using TLog = void(*)(const char* szMessage);

    struct SState final
    {
        std::uint8_t nCurrentBin = 16u;
        std::uint8_t nClosedCases = 0u;
        std::uint16_t nCompletedOperations = 0u;
        std::uint32_t nServicePoints = 0u;
        std::uint32_t nSelectedServiceCar = 0xFFFFFFFFu;
    };

    bool Install(TLog pLog);
    bool IsInstalled() const { return m_bInstalled; }
    bool HasActivePoliceProfile() const;
    SState State() const;
    bool RefreshFromActiveUserProfile();

    // New Service never calls CStartNewCareer for the currently loaded
    // racer. It arms the next different native profile selected or created in
    // MC_ProfileManager as a dedicated Police Career profile.
    bool BeginNewProfileSelection();
    void BeginLoadProfileSelection();
    void CancelProfileSelection();
    bool IsProfileSelectionPending() const;

    void SynchronizeNativeProgress(
        std::uint8_t nCurrentBin,
        std::uint32_t nSelectedServiceCar);
    bool FlushActive();

    // Public for deterministic core tests and executable-profile validation.
    static bool IsNativeProfilePath(const char* szPath);
    static bool BuildSidecarPath(
        const char* szNativePath,
        char* szSidecarPath,
        std::size_t nSidecarPathSize);

private:
    using TCreateFileA = HANDLE(WINAPI*)(
        LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES,
        DWORD, DWORD, HANDLE);
    using TCloseHandle = BOOL(WINAPI*)(HANDLE);

    struct STrackedFile final
    {
        HANDLE hFile = INVALID_HANDLE_VALUE;
        DWORD nDesiredAccess = 0u;
        char szPath[MAX_PATH]{};
    };

    struct SNativeFingerprint final
    {
        std::uint64_t nIdentity = 0u;
        std::uint32_t nFileSize = 0u;
    };

    static HANDLE WINAPI HookCreateFileA(
        LPCSTR szFileName, DWORD nDesiredAccess,
        DWORD nShareMode, LPSECURITY_ATTRIBUTES pSecurity,
        DWORD nCreationDisposition, DWORD nFlags,
        HANDLE hTemplateFile);
    static BOOL WINAPI HookCloseHandle(HANDLE hObject);

    HANDLE OnCreateFileA(
        LPCSTR szFileName, DWORD nDesiredAccess,
        DWORD nShareMode, LPSECURITY_ATTRIBUTES pSecurity,
        DWORD nCreationDisposition, DWORD nFlags,
        HANDLE hTemplateFile);
    BOOL OnCloseHandle(HANDLE hObject);
    void TrackFile(
        HANDLE hFile, const char* szPath,
        DWORD nDesiredAccess);
    bool TakeTrackedFile(
        HANDLE hFile, STrackedFile& tracked);
    void ObserveClosedNativeFile(
        const STrackedFile& tracked, bool bCloseSucceeded);
    void RememberNativeProfilePath(const char* szNativePath);
    bool FindObservedProfilePath(
        const char* szProfileName,
        char* szNativePath,
        std::size_t nNativePathSize) const;
    static bool DiscoverNativeProfilePath(
        const char* szProfileName,
        char* szNativePath,
        std::size_t nNativePathSize);
    bool SnapshotExistingProfiles();
    bool WasProfilePresentBeforeNewService(
        const char* szNativePath) const;
    bool ActivateNativeProfile(const char* szNativePath);
    bool CreatePoliceProfile(const char* szNativePath);
    bool ReadSidecar(
        const char* szNativePath,
        const SNativeFingerprint& fingerprint,
        SState& state) const;
    bool WriteSidecar(
        const char* szNativePath,
        const SNativeFingerprint& fingerprint,
        const SState& state) const;
    static bool FingerprintNativeFile(
        const char* szNativePath,
        SNativeFingerprint& fingerprint);
    static std::uint32_t StateChecksum(
        const void* pData, std::size_t nSize);
    void Log(const char* szMessage) const;

    static CPoliceCareerProfile* s_pInstance;

    mutable CRITICAL_SECTION m_lock{};
    std::array<STrackedFile, 16u> m_trackedFiles{};
    std::array<std::array<char, MAX_PATH>, 16u>
        m_observedProfilePaths{};
    std::array<std::array<char, MAX_PATH>, 16u>
        m_existingProfilesAtNewService{};
    TCreateFileA m_pCreateFileA = nullptr;
    TCloseHandle m_pCloseHandle = nullptr;
    TLog m_pLog = nullptr;
    SState m_state{};
    char m_szActiveNativePath[MAX_PATH]{};
    char m_szNewSelectionBaselineName[32]{};
    bool m_bInstalled = false;
    bool m_bActivePoliceProfile = false;
    bool m_bNewProfileSelectionPending = false;
    bool m_bLoadProfileSelectionPending = false;
};

} // namespace cpa::nfs
