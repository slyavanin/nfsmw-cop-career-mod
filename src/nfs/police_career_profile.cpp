#include "nfs/police_career_profile.hpp"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/game_memory.hpp"
#include "nfs/game_memory.hpp"

namespace cpa::nfs
{
namespace
{

constexpr std::uint32_t kSidecarMagic = 0x43504150u; // "PAPC"
constexpr std::uint16_t kLegacySidecarVersion = 1u;
constexpr std::uint16_t kSidecarVersion = 2u;
constexpr char kSidecarSuffix[] = ".CopPlayerAllyPolice";

#pragma pack(push, 1)
struct SLegacySidecarFile final
{
    std::uint32_t nMagic = kSidecarMagic;
    std::uint16_t nVersion = kLegacySidecarVersion;
    std::uint16_t nSize = 0u;
    std::uint64_t nNativeIdentity = 0u;
    std::uint32_t nNativeFileSize = 0u;
    std::uint8_t nCurrentBin = 16u;
    std::uint8_t nClosedCases = 0u;
    std::uint16_t nCompletedOperations = 0u;
    std::uint32_t nServicePoints = 0u;
    std::uint32_t nSelectedServiceCar = 0xFFFFFFFFu;
    std::uint32_t nChecksum = 0u;
};

struct SSidecarFile final
{
    std::uint32_t nMagic = kSidecarMagic;
    std::uint16_t nVersion = kSidecarVersion;
    std::uint16_t nSize = 0u;
    std::uint64_t nNativeIdentity = 0u;
    std::uint32_t nNativeFileSize = 0u;
    std::uint8_t nCurrentBin = 16u;
    std::uint8_t nClosedCases = 0u;
    std::uint16_t nCompletedOperations = 0u;
    std::uint32_t nServicePoints = 0u;
    std::uint32_t nSelectedServiceCar = 0xFFFFFFFFu;
    std::uint32_t nSelectedRacerCar = 0xFFFFFFFFu;
    std::uint32_t nChecksum = 0u;
};
#pragma pack(pop)

static_assert(
    sizeof(SLegacySidecarFile) == 36u &&
    sizeof(SSidecarFile) == 40u,
    "Police sidecar ABI changed without matching migration logic");

bool EqualPath(const char* pLeft, const char* pRight)
{
    return pLeft && pRight && lstrcmpiA(pLeft, pRight) == 0;
}

const char* LastPathPart(const char* szPath)
{
    if (!szPath) return nullptr;
    const char* pPart = szPath;
    for (const char* p = szPath; *p; ++p)
    {
        if (*p == '\\' || *p == '/') pPart = p + 1;
    }
    return pPart;
}

bool CopyParentPath(
    const char* szPath, char* szParent,
    std::size_t nParentSize)
{
    if (!szPath || !szParent || nParentSize == 0u) return false;
    const std::size_t nLength = std::strlen(szPath);
    if (nLength == 0u || nLength >= nParentSize) return false;
    std::memcpy(szParent, szPath, nLength + 1u);
    char* pEnd = szParent + nLength;
    while (pEnd > szParent &&
           (pEnd[-1] == '\\' || pEnd[-1] == '/'))
    {
        *--pEnd = '\0';
    }
    while (pEnd > szParent &&
           pEnd[-1] != '\\' && pEnd[-1] != '/')
    {
        --pEnd;
    }
    if (pEnd == szParent) return false;
    while (pEnd > szParent &&
           (pEnd[-1] == '\\' || pEnd[-1] == '/'))
    {
        --pEnd;
    }
    *pEnd = '\0';
    return pEnd > szParent;
}

} // namespace

CPoliceCareerProfile* CPoliceCareerProfile::s_pInstance = nullptr;

bool CPoliceCareerProfile::Install(TLog pLog)
{
    if (m_bInstalled) return s_pInstance == this;
    if (s_pInstance) return false;

    auto** const ppCreateFileA = reinterpret_cast<void**>(
        GameMemory::Rebase(
            game::address::global::Kernel32CreateFileAIat));
    auto** const ppCloseHandle = reinterpret_cast<void**>(
        GameMemory::Rebase(
            game::address::global::Kernel32CloseHandleIat));
    if (!GameMemory::IsReadable(ppCreateFileA, sizeof(*ppCreateFileA)) ||
        !GameMemory::IsReadable(ppCloseHandle, sizeof(*ppCloseHandle)) ||
        !GameMemory::IsExecutableAddress(*ppCreateFileA) ||
        !GameMemory::IsExecutableAddress(*ppCloseHandle))
    {
        return false;
    }

    InitializeCriticalSection(&m_lock);
    m_pLog = pLog;
    m_pCreateFileA = reinterpret_cast<TCreateFileA>(*ppCreateFileA);
    m_pCloseHandle = reinterpret_cast<TCloseHandle>(*ppCloseHandle);
    s_pInstance = this;

    DWORD nCreateProtection = 0u;
    DWORD nCloseProtection = 0u;
    if (!VirtualProtect(
            ppCreateFileA, sizeof(*ppCreateFileA),
            PAGE_READWRITE, &nCreateProtection))
    {
        s_pInstance = nullptr;
        m_pCreateFileA = nullptr;
        m_pCloseHandle = nullptr;
        DeleteCriticalSection(&m_lock);
        return false;
    }
    if (!VirtualProtect(
            ppCloseHandle, sizeof(*ppCloseHandle),
            PAGE_READWRITE, &nCloseProtection))
    {
        DWORD nIgnored = 0u;
        VirtualProtect(
            ppCreateFileA, sizeof(*ppCreateFileA),
            nCreateProtection, &nIgnored);
        s_pInstance = nullptr;
        m_pCreateFileA = nullptr;
        m_pCloseHandle = nullptr;
        DeleteCriticalSection(&m_lock);
        return false;
    }

    *ppCreateFileA = reinterpret_cast<void*>(&HookCreateFileA);
    *ppCloseHandle = reinterpret_cast<void*>(&HookCloseHandle);
    DWORD nIgnored = 0u;
    VirtualProtect(
        ppCreateFileA, sizeof(*ppCreateFileA),
        nCreateProtection, &nIgnored);
    VirtualProtect(
        ppCloseHandle, sizeof(*ppCloseHandle),
        nCloseProtection, &nIgnored);
    FlushInstructionCache(
        GetCurrentProcess(), ppCreateFileA,
        sizeof(*ppCreateFileA));
    FlushInstructionCache(
        GetCurrentProcess(), ppCloseHandle,
        sizeof(*ppCloseHandle));
    m_bInstalled = true;
    Log("Police Career native profile persistence hook installed");
    return true;
}

bool CPoliceCareerProfile::HasActivePoliceProfile() const
{
    if (!m_bInstalled) return false;
    EnterCriticalSection(&m_lock);
    const bool bActive = m_bActivePoliceProfile;
    LeaveCriticalSection(&m_lock);
    return bActive;
}

CPoliceCareerProfile::SState CPoliceCareerProfile::State() const
{
    SState state{};
    if (!m_bInstalled) return state;
    EnterCriticalSection(&m_lock);
    state = m_state;
    LeaveCriticalSection(&m_lock);
    return state;
}

bool CPoliceCareerProfile::RefreshFromActiveUserProfile()
{
    if (!m_bInstalled) return false;
    auto** const ppFrontendDatabase =
        reinterpret_cast<std::uint8_t**>(
            GameMemory::Rebase(
                game::address::global::FrontendDatabase));
    if (!GameMemory::IsReadable(
            ppFrontendDatabase, sizeof(*ppFrontendDatabase)) ||
        !GameMemory::IsReadable(
            *ppFrontendDatabase,
            game::layout::FrontendDatabaseUserProfile +
                sizeof(void*)))
    {
        return false;
    }
    auto* const pUserProfile = game::Field<std::uint8_t*>(
        *ppFrontendDatabase,
        game::layout::FrontendDatabaseUserProfile);
    // UserProfile::GetName at 0x0056DB00 is `return this`; the native
    // profile name is therefore the leading NUL-terminated byte string.
    if (!GameMemory::IsReadable(pUserProfile, 16u) ||
        pUserProfile[0] == '\0')
    {
        return false;
    }
    char szProfileName[32]{};
    lstrcpynA(
        szProfileName,
        reinterpret_cast<const char*>(pUserProfile),
        static_cast<int>(sizeof(szProfileName)));
    char szNativePath[MAX_PATH]{};
    if (!FindObservedProfilePath(
            szProfileName, szNativePath,
            sizeof(szNativePath)) &&
        !DiscoverNativeProfilePath(
            szProfileName, szNativePath,
            sizeof(szNativePath)))
    {
        return false;
    }
    RememberNativeProfilePath(szNativePath);

    return ActivateNativeProfile(szNativePath);
}

bool CPoliceCareerProfile::EnsureActivePoliceProfile()
{
    if (!m_bInstalled) return false;
    RefreshFromActiveUserProfile();

    char szNativePath[MAX_PATH]{};
    EnterCriticalSection(&m_lock);
    const bool bAlreadyActive = m_bActivePoliceProfile;
    lstrcpynA(
        szNativePath, m_szActiveNativePath,
        static_cast<int>(sizeof(szNativePath)));
    LeaveCriticalSection(&m_lock);
    if (bAlreadyActive) return true;
    if (szNativePath[0] == '\0')
    {
        Log("Police branch could not resolve the active native profile");
        return false;
    }
    const bool bCreated = CreatePoliceProfile(szNativePath);
    if (bCreated)
    {
        Log("Police branch initialized inside the active player profile");
    }
    return bCreated;
}

void CPoliceCareerProfile::SynchronizeNativeProgress(
    std::uint8_t nCurrentBin)
{
    if (!m_bInstalled) return;
    bool bChanged = false;
    EnterCriticalSection(&m_lock);
    if (m_bActivePoliceProfile)
    {
        if (m_state.nCurrentBin != nCurrentBin)
        {
            m_state.nCurrentBin = nCurrentBin;
            m_state.nClosedCases =
                nCurrentBin >= 1u && nCurrentBin <= 16u
                    ? static_cast<std::uint8_t>(16u - nCurrentBin)
                    : 0u;
            bChanged = true;
        }
    }
    LeaveCriticalSection(&m_lock);
    if (bChanged) FlushActive();
}

void CPoliceCareerProfile::SynchronizeSelectedCars(
    std::uint32_t nSelectedRacerCar,
    std::uint32_t nSelectedServiceCar)
{
    if (!m_bInstalled) return;
    bool bChanged = false;
    EnterCriticalSection(&m_lock);
    if (m_bActivePoliceProfile)
    {
        if (nSelectedRacerCar != 0xFFFFFFFFu &&
            m_state.nSelectedRacerCar != nSelectedRacerCar)
        {
            m_state.nSelectedRacerCar = nSelectedRacerCar;
            bChanged = true;
        }
        if (nSelectedServiceCar != 0xFFFFFFFFu &&
            m_state.nSelectedServiceCar != nSelectedServiceCar)
        {
            m_state.nSelectedServiceCar = nSelectedServiceCar;
            bChanged = true;
        }
    }
    LeaveCriticalSection(&m_lock);
    if (bChanged) FlushActive();
}

bool CPoliceCareerProfile::FlushActive()
{
    char szNativePath[MAX_PATH]{};
    SState state{};
    EnterCriticalSection(&m_lock);
    const bool bActive = m_bActivePoliceProfile;
    if (bActive)
    {
        lstrcpynA(
            szNativePath, m_szActiveNativePath,
            static_cast<int>(sizeof(szNativePath)));
        state = m_state;
    }
    LeaveCriticalSection(&m_lock);
    if (!bActive || szNativePath[0] == '\0') return false;

    SNativeFingerprint fingerprint{};
    return FingerprintNativeFile(szNativePath, fingerprint) &&
        WriteSidecar(szNativePath, fingerprint, state);
}

bool CPoliceCareerProfile::IsNativeProfilePath(
    const char* szPath)
{
    if (!szPath || szPath[0] == '\0') return false;
    const char* const szFile = LastPathPart(szPath);
    if (!szFile || szFile[0] == '\0' ||
        std::strchr(szFile, '.') != nullptr)
    {
        return false;
    }

    char szParent[MAX_PATH]{};
    char szGrandParent[MAX_PATH]{};
    if (!CopyParentPath(
            szPath, szParent, sizeof(szParent)) ||
        !CopyParentPath(
            szParent, szGrandParent, sizeof(szGrandParent)))
    {
        return false;
    }
    const char* const szProfileDirectory =
        LastPathPart(szParent);
    const char* const szSaveDirectory =
        LastPathPart(szGrandParent);
    return szProfileDirectory && szSaveDirectory &&
        lstrcmpiA(szFile, szProfileDirectory) == 0 &&
        lstrcmpiA(szSaveDirectory, "NFS Most Wanted") == 0;
}

bool CPoliceCareerProfile::BuildSidecarPath(
    const char* szNativePath, char* szSidecarPath,
    std::size_t nSidecarPathSize)
{
    if (!szNativePath || !szSidecarPath ||
        nSidecarPathSize == 0u)
    {
        return false;
    }
    const std::size_t nNativeLength =
        std::strlen(szNativePath);
    const std::size_t nSuffixLength =
        sizeof(kSidecarSuffix) - 1u;
    if (nNativeLength + nSuffixLength + 1u >
        nSidecarPathSize)
    {
        return false;
    }
    std::memcpy(
        szSidecarPath, szNativePath,
        nNativeLength);
    std::memcpy(
        szSidecarPath + nNativeLength,
        kSidecarSuffix, nSuffixLength + 1u);
    return true;
}

HANDLE WINAPI CPoliceCareerProfile::HookCreateFileA(
    LPCSTR szFileName, DWORD nDesiredAccess,
    DWORD nShareMode, LPSECURITY_ATTRIBUTES pSecurity,
    DWORD nCreationDisposition, DWORD nFlags,
    HANDLE hTemplateFile)
{
    return s_pInstance
        ? s_pInstance->OnCreateFileA(
              szFileName, nDesiredAccess, nShareMode,
              pSecurity, nCreationDisposition,
              nFlags, hTemplateFile)
        : INVALID_HANDLE_VALUE;
}

BOOL WINAPI CPoliceCareerProfile::HookCloseHandle(
    HANDLE hObject)
{
    return s_pInstance
        ? s_pInstance->OnCloseHandle(hObject)
        : FALSE;
}

HANDLE CPoliceCareerProfile::OnCreateFileA(
    LPCSTR szFileName, DWORD nDesiredAccess,
    DWORD nShareMode, LPSECURITY_ATTRIBUTES pSecurity,
    DWORD nCreationDisposition, DWORD nFlags,
    HANDLE hTemplateFile)
{
    const HANDLE hFile = m_pCreateFileA
        ? m_pCreateFileA(
              szFileName, nDesiredAccess, nShareMode,
              pSecurity, nCreationDisposition,
              nFlags, hTemplateFile)
        : INVALID_HANDLE_VALUE;
    if (hFile != INVALID_HANDLE_VALUE &&
        (nDesiredAccess & (GENERIC_READ | GENERIC_WRITE)) != 0u &&
        IsNativeProfilePath(szFileName))
    {
        TrackFile(hFile, szFileName, nDesiredAccess);
    }
    return hFile;
}

BOOL CPoliceCareerProfile::OnCloseHandle(HANDLE hObject)
{
    STrackedFile tracked{};
    const bool bTracked = TakeTrackedFile(hObject, tracked);
    const BOOL bClosed = m_pCloseHandle
        ? m_pCloseHandle(hObject)
        : FALSE;
    if (bTracked)
    {
        ObserveClosedNativeFile(tracked, bClosed != FALSE);
    }
    return bClosed;
}

void CPoliceCareerProfile::TrackFile(
    HANDLE hFile, const char* szPath,
    DWORD nDesiredAccess)
{
    EnterCriticalSection(&m_lock);
    STrackedFile* pSlot = nullptr;
    for (auto& tracked : m_trackedFiles)
    {
        if (tracked.hFile == hFile)
        {
            pSlot = &tracked;
            break;
        }
        if (!pSlot && tracked.hFile == INVALID_HANDLE_VALUE)
        {
            pSlot = &tracked;
        }
    }
    if (pSlot)
    {
        pSlot->hFile = hFile;
        pSlot->nDesiredAccess = nDesiredAccess;
        lstrcpynA(
            pSlot->szPath, szPath,
            static_cast<int>(sizeof(pSlot->szPath)));
    }
    LeaveCriticalSection(&m_lock);
}

bool CPoliceCareerProfile::TakeTrackedFile(
    HANDLE hFile, STrackedFile& tracked)
{
    bool bFound = false;
    EnterCriticalSection(&m_lock);
    for (auto& candidate : m_trackedFiles)
    {
        if (candidate.hFile == hFile)
        {
            tracked = candidate;
            candidate = {};
            candidate.hFile = INVALID_HANDLE_VALUE;
            bFound = true;
            break;
        }
    }
    LeaveCriticalSection(&m_lock);
    return bFound;
}

void CPoliceCareerProfile::ObserveClosedNativeFile(
    const STrackedFile& tracked, bool bCloseSucceeded)
{
    if (!bCloseSucceeded) return;
    RememberNativeProfilePath(tracked.szPath);
    bool bActivePath = false;
    EnterCriticalSection(&m_lock);
    bActivePath = m_bActivePoliceProfile &&
        EqualPath(tracked.szPath, m_szActiveNativePath);
    LeaveCriticalSection(&m_lock);
    if ((tracked.nDesiredAccess & GENERIC_WRITE) != 0u &&
        bActivePath)
    {
        FlushActive();
        Log("Police Career sidecar synchronized after native profile save");
    }
}

void CPoliceCareerProfile::RememberNativeProfilePath(
    const char* szNativePath)
{
    if (!IsNativeProfilePath(szNativePath)) return;
    EnterCriticalSection(&m_lock);
    std::array<char, MAX_PATH>* pEmpty = nullptr;
    for (auto& path : m_observedProfilePaths)
    {
        if (path[0] != '\0' && EqualPath(path.data(), szNativePath))
        {
            LeaveCriticalSection(&m_lock);
            return;
        }
        if (!pEmpty && path[0] == '\0') pEmpty = &path;
    }
    if (pEmpty)
    {
        lstrcpynA(
            pEmpty->data(), szNativePath,
            static_cast<int>(pEmpty->size()));
    }
    LeaveCriticalSection(&m_lock);
}

bool CPoliceCareerProfile::FindObservedProfilePath(
    const char* szProfileName, char* szNativePath,
    std::size_t nNativePathSize) const
{
    if (!szProfileName || !szNativePath || nNativePathSize == 0u)
    {
        return false;
    }
    bool bFound = false;
    EnterCriticalSection(&m_lock);
    for (const auto& path : m_observedProfilePaths)
    {
        if (path[0] != '\0' &&
            lstrcmpiA(LastPathPart(path.data()), szProfileName) == 0)
        {
            lstrcpynA(
                szNativePath, path.data(),
                static_cast<int>(nNativePathSize));
            bFound = true;
            break;
        }
    }
    LeaveCriticalSection(&m_lock);
    return bFound;
}

bool CPoliceCareerProfile::DiscoverNativeProfilePath(
    const char* szProfileName, char* szNativePath,
    std::size_t nNativePathSize)
{
    if (!szProfileName || szProfileName[0] == '\0' ||
        !szNativePath || nNativePathSize == 0u)
    {
        return false;
    }
    char szUserProfile[MAX_PATH]{};
    const DWORD nUserProfileLength = GetEnvironmentVariableA(
        "USERPROFILE", szUserProfile,
        static_cast<DWORD>(sizeof(szUserProfile)));
    if (nUserProfileLength == 0u ||
        nUserProfileLength >= sizeof(szUserProfile))
    {
        return false;
    }
    constexpr const char* kDocumentDirectories[] = {
        "Documents", "My Documents"
    };
    for (const char* szDocuments : kDocumentDirectories)
    {
        const std::size_t nRequired =
            std::strlen(szUserProfile) +
            std::strlen(szDocuments) +
            (2u * std::strlen(szProfileName)) +
            sizeof("\\\\NFS Most Wanted\\\\");
        if (nRequired > nNativePathSize) continue;
        lstrcpynA(
            szNativePath, szUserProfile,
            static_cast<int>(nNativePathSize));
        lstrcatA(szNativePath, "\\");
        lstrcatA(szNativePath, szDocuments);
        lstrcatA(szNativePath, "\\NFS Most Wanted\\");
        lstrcatA(szNativePath, szProfileName);
        lstrcatA(szNativePath, "\\");
        lstrcatA(szNativePath, szProfileName);
        const DWORD nAttributes = GetFileAttributesA(szNativePath);
        if (nAttributes != INVALID_FILE_ATTRIBUTES &&
            (nAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0u &&
            IsNativeProfilePath(szNativePath))
        {
            return true;
        }
    }
    szNativePath[0] = '\0';
    return false;
}

bool CPoliceCareerProfile::ActivateNativeProfile(
    const char* szNativePath)
{
    EnterCriticalSection(&m_lock);
    const bool bAlreadyActive =
        m_bActivePoliceProfile &&
        EqualPath(m_szActiveNativePath, szNativePath);
    LeaveCriticalSection(&m_lock);
    if (bAlreadyActive)
    {
        return true;
    }

    SNativeFingerprint fingerprint{};
    SState state{};
    const bool bFingerprint =
        FingerprintNativeFile(szNativePath, fingerprint);
    const bool bPolice = bFingerprint &&
        ReadSidecar(szNativePath, fingerprint, state);

    EnterCriticalSection(&m_lock);
    lstrcpynA(
        m_szActiveNativePath, szNativePath,
        static_cast<int>(sizeof(m_szActiveNativePath)));
    m_bActivePoliceProfile = bPolice;
    if (bPolice) m_state = state;
    LeaveCriticalSection(&m_lock);

    if (bPolice)
    {
        Log("Police Career sidecar matched the active native profile");
    }
    return bPolice;
}

bool CPoliceCareerProfile::CreatePoliceProfile(
    const char* szNativePath)
{
    SNativeFingerprint fingerprint{};
    if (!FingerprintNativeFile(szNativePath, fingerprint))
    {
        Log("Police Career could not fingerprint the selected native profile");
        return false;
    }
    SState state{};
    if (!WriteSidecar(szNativePath, fingerprint, state))
    {
        Log("Police Career could not create its profile sidecar");
        return false;
    }

    EnterCriticalSection(&m_lock);
    lstrcpynA(
        m_szActiveNativePath, szNativePath,
        static_cast<int>(sizeof(m_szActiveNativePath)));
    m_state = state;
    m_bActivePoliceProfile = true;
    LeaveCriticalSection(&m_lock);
    Log("Police branch state created beside the native save");
    return true;
}

bool CPoliceCareerProfile::ReadSidecar(
    const char* szNativePath,
    const SNativeFingerprint& fingerprint,
    SState& state) const
{
    char szSidecarPath[MAX_PATH]{};
    if (!BuildSidecarPath(
            szNativePath, szSidecarPath,
            sizeof(szSidecarPath)))
    {
        return false;
    }
    HANDLE hFile = CreateFileA(
        szSidecarPath, GENERIC_READ, FILE_SHARE_READ,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
        nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;
    union SFileBuffer
    {
        SLegacySidecarFile legacy;
        SSidecarFile current;
    } file{};
    const DWORD nFileSize = GetFileSize(hFile, nullptr);
    DWORD nRead = 0u;
    const bool bKnownSize =
        nFileSize == sizeof(SLegacySidecarFile) ||
        nFileSize == sizeof(SSidecarFile);
    const bool bRead = bKnownSize && ReadFile(
        hFile, &file, nFileSize, &nRead, nullptr) != FALSE;
    CloseHandle(hFile);
    if (!bRead || nRead != nFileSize)
    {
        return false;
    }

    if (nFileSize == sizeof(SLegacySidecarFile))
    {
        auto& legacy = file.legacy;
        const std::uint32_t nChecksum = legacy.nChecksum;
        legacy.nChecksum = 0u;
        if (legacy.nMagic != kSidecarMagic ||
            legacy.nVersion != kLegacySidecarVersion ||
            legacy.nSize != sizeof(legacy) ||
            legacy.nNativeIdentity != fingerprint.nIdentity ||
            legacy.nNativeFileSize != fingerprint.nFileSize ||
            nChecksum != StateChecksum(&legacy, sizeof(legacy)))
        {
            return false;
        }
        state.nCurrentBin = legacy.nCurrentBin;
        state.nClosedCases = legacy.nClosedCases;
        state.nCompletedOperations = legacy.nCompletedOperations;
        state.nServicePoints = legacy.nServicePoints;
        state.nSelectedServiceCar = legacy.nSelectedServiceCar;
        state.nSelectedRacerCar = 0xFFFFFFFFu;
        Log("Police Career loaded a v1 sidecar; racer-car migration is pending");
        return true;
    }

    auto& current = file.current;
    const std::uint32_t nChecksum = current.nChecksum;
    current.nChecksum = 0u;
    if (current.nMagic != kSidecarMagic ||
        current.nVersion != kSidecarVersion ||
        current.nSize != sizeof(current) ||
        current.nNativeIdentity != fingerprint.nIdentity ||
        current.nNativeFileSize != fingerprint.nFileSize ||
        nChecksum != StateChecksum(&current, sizeof(current)))
    {
        return false;
    }
    state.nCurrentBin = current.nCurrentBin;
    state.nClosedCases = current.nClosedCases;
    state.nCompletedOperations = current.nCompletedOperations;
    state.nServicePoints = current.nServicePoints;
    state.nSelectedServiceCar = current.nSelectedServiceCar;
    state.nSelectedRacerCar = current.nSelectedRacerCar;
    return true;
}

bool CPoliceCareerProfile::WriteSidecar(
    const char* szNativePath,
    const SNativeFingerprint& fingerprint,
    const SState& state) const
{
    char szSidecarPath[MAX_PATH]{};
    char szTemporaryPath[MAX_PATH]{};
    if (!BuildSidecarPath(
            szNativePath, szSidecarPath,
            sizeof(szSidecarPath)) ||
        lstrlenA(szSidecarPath) + 5 >= MAX_PATH)
    {
        return false;
    }
    lstrcpynA(
        szTemporaryPath, szSidecarPath,
        static_cast<int>(sizeof(szTemporaryPath)));
    lstrcatA(szTemporaryPath, ".new");

    SSidecarFile file{};
    file.nSize = static_cast<std::uint16_t>(sizeof(file));
    file.nNativeIdentity = fingerprint.nIdentity;
    file.nNativeFileSize = fingerprint.nFileSize;
    file.nCurrentBin = state.nCurrentBin;
    file.nClosedCases = state.nClosedCases;
    file.nCompletedOperations = state.nCompletedOperations;
    file.nServicePoints = state.nServicePoints;
    file.nSelectedServiceCar = state.nSelectedServiceCar;
    file.nSelectedRacerCar = state.nSelectedRacerCar;
    file.nChecksum = 0u;
    file.nChecksum = StateChecksum(&file, sizeof(file));

    HANDLE hFile = CreateFileA(
        szTemporaryPath, GENERIC_WRITE, 0u, nullptr,
        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;
    DWORD nWritten = 0u;
    const bool bWritten = WriteFile(
        hFile, &file, sizeof(file), &nWritten, nullptr) != FALSE &&
        nWritten == sizeof(file) &&
        FlushFileBuffers(hFile) != FALSE;
    CloseHandle(hFile);
    if (!bWritten)
    {
        DeleteFileA(szTemporaryPath);
        return false;
    }
    if (!MoveFileExA(
            szTemporaryPath, szSidecarPath,
            MOVEFILE_REPLACE_EXISTING |
                MOVEFILE_WRITE_THROUGH))
    {
        DeleteFileA(szTemporaryPath);
        return false;
    }
    return true;
}

bool CPoliceCareerProfile::FingerprintNativeFile(
    const char* szNativePath,
    SNativeFingerprint& fingerprint)
{
    HANDLE hFile = CreateFileA(
        szNativePath, GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER nSize{};
    const bool bRead = GetFileSizeEx(hFile, &nSize) != FALSE &&
        nSize.QuadPart >= 0x44ll &&
        nSize.QuadPart <= 0xFFFFFFFFll;
    CloseHandle(hFile);
    if (!bRead) return false;

    std::uint64_t nHash = 1469598103934665603ull;
    const auto mix = [&nHash](const std::uint8_t* p, std::size_t n)
    {
        for (std::size_t i = 0u; i < n; ++i)
        {
            nHash ^= p[i];
            nHash *= 1099511628211ull;
        }
    };
    // The save header contains checksums and mutable campaign state. Hashing
    // it would invalidate the sidecar after the very next stock save. The
    // stable identity is the adjacent native profile name plus its fixed
    // serializer size; the path is already constrained to NAME\\NAME.
    const char* const szProfileName = LastPathPart(szNativePath);
    for (const char* p = szProfileName; p && *p; ++p)
    {
        const unsigned char nCharacter =
            static_cast<unsigned char>(*p);
        const std::uint8_t nUpper = static_cast<std::uint8_t>(
            nCharacter >= 'a' && nCharacter <= 'z'
                ? nCharacter - ('a' - 'A')
                : nCharacter);
        mix(&nUpper, 1u);
    }
    const std::uint32_t nFileSize =
        static_cast<std::uint32_t>(nSize.QuadPart);
    mix(
        reinterpret_cast<const std::uint8_t*>(&nFileSize),
        sizeof(nFileSize));
    fingerprint.nIdentity = nHash;
    fingerprint.nFileSize = nFileSize;
    return true;
}

std::uint32_t CPoliceCareerProfile::StateChecksum(
    const void* pData, std::size_t nSize)
{
    const auto* pBytes =
        static_cast<const std::uint8_t*>(pData);
    std::uint32_t nHash = 2166136261u;
    for (std::size_t i = 0u; i < nSize; ++i)
    {
        nHash ^= pBytes[i];
        nHash *= 16777619u;
    }
    return nHash;
}

void CPoliceCareerProfile::Log(
    const char* szMessage) const
{
    if (m_pLog && szMessage) m_pLog(szMessage);
}

} // namespace cpa::nfs
