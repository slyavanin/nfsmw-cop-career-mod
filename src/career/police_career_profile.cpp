#include "career/police_career_profile.hpp"
#include "game/game.hpp"
#include "career/constants/career_constants.hpp"
#include "nfs/mw05/constants.hpp"

#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>

#include "campaign/police_fleet.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/native.hpp"

namespace cpa::career
{
namespace
{
constexpr std::uint32_t kSidecarMagic = 0x43504150u; // "PAPC"
constexpr std::uint16_t kLegacySidecarVersion = 1u;
constexpr std::uint16_t kCarIsolationSidecarVersion = 2u;
constexpr std::uint16_t kCampaignSidecarVersion = 3u;
constexpr std::uint16_t kSidecarVersion = 4u;
constexpr std::uint16_t kPhoneSidecarVersion = 5u;
constexpr std::uint16_t kVehicleSidecarVersion = 6u;
constexpr std::uint16_t kExperienceSidecarVersion = 7u;
constexpr std::uint16_t kModelFleetSidecarVersion = 8u;
constexpr char kSidecarSuffix[] = ".CopPlayerAllyPolice";

#pragma pack(push, 1)
struct SLegacySidecarFile final
{
    std::uint32_t nMagic = kSidecarMagic;
    std::uint16_t nVersion = kLegacySidecarVersion;
    std::uint16_t nSize = 0u;
    std::uint64_t nNativeIdentity = 0u;
    std::uint32_t nNativeFileSize = 0u;
    std::uint8_t nCurrentBin = PoliceCampaignFirstBin;
    std::uint8_t nClosedCases = 0u;
    std::uint16_t nCompletedOperations = 0u;
    std::uint32_t nServicePoints = 0u;
    std::uint32_t nSelectedServiceCar = game::car_record::InvalidKey;
    std::uint32_t nChecksum = 0u;
};

struct SCarIsolationSidecarFile final
{
    std::uint32_t nMagic = kSidecarMagic;
    std::uint16_t nVersion = kCarIsolationSidecarVersion;
    std::uint16_t nSize = 0u;
    std::uint64_t nNativeIdentity = 0u;
    std::uint32_t nNativeFileSize = 0u;
    std::uint8_t nCurrentBin = PoliceCampaignFirstBin;
    std::uint8_t nClosedCases = 0u;
    std::uint16_t nCompletedOperations = 0u;
    std::uint32_t nServicePoints = 0u;
    std::uint32_t nSelectedServiceCar = game::car_record::InvalidKey;
    std::uint32_t nSelectedRacerCar = game::car_record::InvalidKey;
    std::uint32_t nChecksum = 0u;
};

struct SSidecarFile final
{
    std::uint32_t nMagic = kSidecarMagic;
    std::uint16_t nVersion = kSidecarVersion;
    std::uint16_t nSize = 0u;
    std::uint64_t nNativeIdentity = 0u;
    std::uint32_t nNativeFileSize = 0u;
    std::uint8_t nCurrentBin = PoliceCampaignFirstBin;
    std::uint8_t nClosedCases = 0u;
    std::uint16_t nCompletedOperations = 0u;
    std::uint32_t nServicePoints = 0u;
    std::uint32_t nSelectedServiceCar = game::car_record::InvalidKey;
    std::uint32_t nSelectedRacerCar = game::car_record::InvalidKey;
    std::uint8_t nCompletedOperationMasks[PoliceCampaignCaseCount]{};
    std::uint8_t nBestOperationRatings[PoliceCampaignCaseCount * PoliceCampaignMaximumOperationsPerCase]{};
    std::uint16_t nCompletedWarrantMask = 0u;
    std::uint32_t nTotalArrests = 0u;
    std::uint32_t nEscapedSuspects = 0u;
    std::uint32_t nProgressGeneration = 0u;
    std::uint8_t nCampaignCompleted = 0u;
    std::uint8_t nPendingFleetNotificationMask = 0u;
    std::uint8_t nShownFleetNotificationMask = kStarterFleetNotificationMask;
    std::uint8_t nReserved = 0u;
    std::uint32_t nChecksum = 0u;
};

struct SPhoneSidecarFile final
{
    SSidecarFile previous{};
    CPoliceCareerProfile::SPhoneMessage messages[kPromotionMessageCount]{};
    std::uint32_t nChecksum = 0u;
};

struct SVehicleSidecarFile final
{
    SPhoneSidecarFile previous{};
    CPoliceCareerProfile::SVehicleArrests vehicles[kVehicleArrestRecordCount]{};
    std::uint32_t nChecksum = 0u;
};

struct SExperienceSidecarFile final
{
    SVehicleSidecarFile previous{};
    std::uint32_t nExperience = 0u;
    std::uint32_t nChecksum = 0u;
};

struct SModelFleetSidecarFile final
{
    SExperienceSidecarFile previous{};
    std::uint16_t nPendingFleetNotificationMask = 0u;
    std::uint16_t nShownFleetNotificationMask = kStarterFleetNotificationMask;
    std::uint32_t nChecksum = 0u;
};
#pragma pack(pop)

static_assert(
    sizeof(SLegacySidecarFile) == kLegacySidecarSize && sizeof(SCarIsolationSidecarFile) == kCarIsolationSidecarSize &&
    sizeof(SSidecarFile) == kCampaignSidecarSize && sizeof(SPhoneSidecarFile) == kPhoneSidecarSize && sizeof(
        SVehicleSidecarFile) == kVehicleSidecarSize && sizeof(SExperienceSidecarFile) == kExperienceSidecarSize &&
    sizeof(SModelFleetSidecarFile) == 1832u,
    "Police sidecar ABI changed without matching migration logic"
);

// Versions before v7 did not store XP. Migrate using their historical five
// rank thresholds, not the new configurable service-bin mapping.
std::uint32_t LegacyRankExperience(std::uint8_t bin)
{
    if (bin < 1 || bin > 16)
    {
        return 0;
    }
    if (bin == 1)
    {
        return 500000;
    }
    if (bin <= 4)
    {
        return 250000;
    }
    if (bin <= 8)
    {
        return 100000;
    }
    if (bin <= 12)
    {
        return 25000;
    }
    return 0;
}

bool EqualPath(const char* pLeft, const char* pRight)
{
    return pLeft && pRight && lstrcmpiA(pLeft, pRight) == 0;
}

const char* LastPathPart(const char* szPath)
{
    if (!szPath)
    {
        return nullptr;
    }
    const char* pPart = szPath;
    for (const char* p = szPath; *p; ++p)
    {
        if (*p == '\\' || *p == '/')
        {
            pPart = p + 1;
        }
    }
    return pPart;
}

bool CopyParentPath(const char* szPath, char* szParent, std::size_t nParentSize)
{
    if (!szPath || !szParent || nParentSize == 0u)
    {
        return false;
    }
    const std::size_t nLength = std::strlen(szPath);
    if (nLength == 0u || nLength >= nParentSize)
    {
        return false;
    }
    std::memcpy(szParent, szPath, nLength + 1u);
    char* pEnd = szParent + nLength;
    while (pEnd > szParent && (pEnd[-1] == '\\' || pEnd[-1] == '/'))
    {
        *--pEnd = '\0';
    }
    while (pEnd > szParent && pEnd[-1] != '\\' && pEnd[-1] != '/')
    {
        --pEnd;
    }
    if (pEnd == szParent)
    {
        return false;
    }
    while (pEnd > szParent && (pEnd[-1] == '\\' || pEnd[-1] == '/'))
    {
        --pEnd;
    }
    *pEnd = '\0';
    return pEnd > szParent;
}
} // namespace

bool CPoliceCareerProfile::Install(TLog pLog)
{
    if (m_bInstalled)
    {
        return s_pInstance == this;
    }
    if (s_pInstance)
    {
        return false;
    }

    auto** const ppCreateFileA = reinterpret_cast<void**>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::global::Kernel32CreateFileAIat
    ));
    auto** const ppCloseHandle = reinterpret_cast<void**>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::global::Kernel32CloseHandleIat
    ));
    if (!g_pGame->pPlatform->pMemory->IsReadable(ppCreateFileA, sizeof(*ppCreateFileA)) || !g_pGame->pPlatform->pMemory
        ->IsReadable(ppCloseHandle, sizeof(*ppCloseHandle)) || !g_pGame->pPlatform->pMemory->
                                                                         IsExecutableAddress(*ppCreateFileA) || !g_pGame
        ->pPlatform->pMemory->IsExecutableAddress(*ppCloseHandle))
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
    if (!VirtualProtect(ppCreateFileA, sizeof(*ppCreateFileA), PAGE_READWRITE, &nCreateProtection))
    {
        s_pInstance = nullptr;
        m_pCreateFileA = nullptr;
        m_pCloseHandle = nullptr;
        DeleteCriticalSection(&m_lock);
        return false;
    }
    if (!VirtualProtect(ppCloseHandle, sizeof(*ppCloseHandle), PAGE_READWRITE, &nCloseProtection))
    {
        DWORD nIgnored = 0u;
        VirtualProtect(ppCreateFileA, sizeof(*ppCreateFileA), nCreateProtection, &nIgnored);
        s_pInstance = nullptr;
        m_pCreateFileA = nullptr;
        m_pCloseHandle = nullptr;
        DeleteCriticalSection(&m_lock);
        return false;
    }

    *ppCreateFileA = reinterpret_cast<void*>(&HookCreateFileA);
    *ppCloseHandle = reinterpret_cast<void*>(&HookCloseHandle);
    DWORD nIgnored = 0u;
    VirtualProtect(ppCreateFileA, sizeof(*ppCreateFileA), nCreateProtection, &nIgnored);
    VirtualProtect(ppCloseHandle, sizeof(*ppCloseHandle), nCloseProtection, &nIgnored);
    FlushInstructionCache(GetCurrentProcess(), ppCreateFileA, sizeof(*ppCreateFileA));
    FlushInstructionCache(GetCurrentProcess(), ppCloseHandle, sizeof(*ppCloseHandle));
    m_bInstalled = true;
    Log("Police Career native profile persistence hook installed");
    return true;
}

bool CPoliceCareerProfile::HasActivePoliceProfile() const
{
    if (!m_bInstalled)
    {
        return false;
    }
    EnterCriticalSection(&m_lock);
    const bool bActive = m_bActivePoliceProfile;
    LeaveCriticalSection(&m_lock);
    return bActive;
}

CPoliceCareerProfile::SState CPoliceCareerProfile::State() const
{
    SState state{};
    if (!m_bInstalled)
    {
        return state;
    }
    EnterCriticalSection(&m_lock);
    state = m_state;
    LeaveCriticalSection(&m_lock);
    return state;
}

bool CPoliceCareerProfile::RefreshFromActiveUserProfile()
{
    if (!m_bInstalled)
    {
        return false;
    }
    auto** const ppFrontendDatabase = reinterpret_cast<std::uint8_t**>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::global::FrontendDatabase
    ));
    if (!g_pGame->pPlatform->pMemory->IsReadable(ppFrontendDatabase, sizeof(*ppFrontendDatabase)) || !g_pGame->pPlatform
        ->pMemory->IsReadable(*ppFrontendDatabase, game::layout::FrontendDatabaseUserProfile + sizeof(void*)))
    {
        return false;
    }
    auto* const pUserProfile = game::Field<std::uint8_t*>(
        *ppFrontendDatabase,
        game::layout::FrontendDatabaseUserProfile
    );
    // UserProfile::GetName at 0x0056DB00 is `return this`; the native
    // profile name is therefore the leading NUL-terminated byte string.
    if (!g_pGame->pPlatform->pMemory->IsReadable(pUserProfile, kNativeProfileNameExtent) || pUserProfile[0] == '\0')
    {
        return false;
    }
    static constexpr std::size_t kProfileNameCapacity = 32;
    char szProfileName[kProfileNameCapacity]{};
    lstrcpynA(szProfileName, reinterpret_cast<const char*>(pUserProfile), sizeof(szProfileName));
    char szNativePath[MAX_PATH]{};
    if (!FindObservedProfilePath(szProfileName, szNativePath, sizeof(szNativePath)) && !DiscoverNativeProfilePath(
            szProfileName,
            szNativePath,
            sizeof(szNativePath)
        ))
    {
        return false;
    }
    RememberNativeProfilePath(szNativePath);

    return ActivateNativeProfile(szNativePath);
}

bool CPoliceCareerProfile::EnsureActivePoliceProfile()
{
    if (!m_bInstalled)
    {
        return false;
    }
    RefreshFromActiveUserProfile();

    char szNativePath[MAX_PATH]{};
    EnterCriticalSection(&m_lock);
    const bool bAlreadyActive = m_bActivePoliceProfile;
    lstrcpynA(szNativePath, m_szActiveNativePath, sizeof(szNativePath));
    LeaveCriticalSection(&m_lock);
    if (bAlreadyActive)
    {
        return true;
    }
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

void CPoliceCareerProfile::SynchronizeSelectedCars(std::uint32_t nSelectedRacerCar, std::uint32_t nSelectedServiceCar)
{
    if (!m_bInstalled)
    {
        return;
    }
    bool bChanged = false;
    EnterCriticalSection(&m_lock);
    if (m_bActivePoliceProfile)
    {
        if (nSelectedRacerCar != game::car_record::InvalidKey && m_state.nSelectedRacerCar != nSelectedRacerCar)
        {
            m_state.nSelectedRacerCar = nSelectedRacerCar;
            bChanged = true;
        }
        if (nSelectedServiceCar != game::car_record::InvalidKey && m_state.nSelectedServiceCar != nSelectedServiceCar)
        {
            m_state.nSelectedServiceCar = nSelectedServiceCar;
            bChanged = true;
        }
    }
    LeaveCriticalSection(&m_lock);
    if (bChanged)
    {
        FlushActive();
    }
}

PoliceCampaignResult CPoliceCareerProfile::RecordRaceResult(
    bool bVictory,
    std::uint8_t nArrests,
    std::uint8_t nEscapedSuspects,
    std::uint32_t nCashReward,
    std::uint8_t nBlacklistOpponentBin
)
{
    PoliceCampaignResult result{};
    if (!m_bInstalled)
    {
        return result;
    }
    EnterCriticalSection(&m_lock);
    if (m_bActivePoliceProfile)
    {
        result = g_pGame->pCareer->pCampaign->RecordRaceResult(
            m_state,
            bVictory,
            nArrests,
            nEscapedSuspects,
            nBlacklistOpponentBin
        );
        // Completion XP also applies after the last story case, and on replays.
        const auto experienceReward = bVictory ? g_pGame->pCareer->pProgression->RaceExperience(nCashReward) : 0u;
        if (experienceReward != 0u)
        {
            AwardExperienceLocked(experienceReward);
            result.nAwardedExperience = experienceReward;
            result.bChanged = true;
            ++m_state.nProgressGeneration;
        }
    }
    LeaveCriticalSection(&m_lock);
    if (result.bChanged && !FlushActive())
    {
        Log("Police Career result is live but its sidecar flush failed");
    }
    return result;
}

bool CPoliceCareerProfile::PendingFleetNotification(std::size_t& nFleetIndex) const
{
    if (!m_bInstalled)
    {
        return false;
    }
    std::uint16_t nPending = 0u;
    EnterCriticalSection(&m_lock);
    if (m_bActivePoliceProfile)
    {
        nPending = static_cast<std::uint16_t>(m_state.nPendingFleetNotificationMask & ~m_state.
                                              nShownFleetNotificationMask);
    }
    LeaveCriticalSection(&m_lock);
    for (std::size_t index = 1u; index < g_pGame->pCareer->pFleet->Vehicles().size(); ++index)
    {
        if ((nPending & (1u << index)) != 0u)
        {
            nFleetIndex = index;
            return true;
        }
    }
    return false;
}

bool CPoliceCareerProfile::MarkFleetNotificationShown(std::size_t nFleetIndex)
{
    if (!m_bInstalled || nFleetIndex >= g_pGame->pCareer->pFleet->Vehicles().size())
    {
        return false;
    }
    const std::uint16_t nBit = static_cast<std::uint16_t>(1u << nFleetIndex);
    bool bChanged = false;
    EnterCriticalSection(&m_lock);
    if (m_bActivePoliceProfile && (m_state.nPendingFleetNotificationMask & nBit) != 0u)
    {
        m_state.nPendingFleetNotificationMask = static_cast<std::uint16_t>(
            m_state.nPendingFleetNotificationMask & ~nBit);
        m_state.nShownFleetNotificationMask |= nBit;
        bChanged = true;
    }
    LeaveCriticalSection(&m_lock);
    if (!bChanged)
    {
        return false;
    }
    if (!FlushActive())
    {
        Log("Police fleet notification was acknowledged but its sidecar flush failed");
    }
    return true;
}

bool CPoliceCareerProfile::FlushActive()
{
    char szNativePath[MAX_PATH]{};
    SState state{};
    EnterCriticalSection(&m_lock);
    const bool bActive = m_bActivePoliceProfile;
    if (bActive)
    {
        lstrcpynA(szNativePath, m_szActiveNativePath, sizeof(szNativePath));
        state = m_state;
    }
    LeaveCriticalSection(&m_lock);
    if (!bActive || szNativePath[0] == '\0')
    {
        return false;
    }

    SNativeFingerprint fingerprint{};
    return FingerprintNativeFile(szNativePath, fingerprint) && WriteSidecar(szNativePath, fingerprint, state);
}

std::uint32_t CPoliceCareerProfile::VehicleArrests(std::uint32_t key) const
{
    if (!m_bInstalled || key == game::car_record::InvalidKey)
    {
        return 0u;
    }
    EnterCriticalSection(&m_lock);
    std::uint32_t count = 0u;
    if (m_bActivePoliceProfile)
    {
        for (const auto& entry : m_state.vehicleArrests)
        {
            if (entry.key == key)
            {
                count = entry.count;
                break;
            }
        }
    }
    LeaveCriticalSection(&m_lock);
    return count;
}

std::uint32_t CPoliceCareerProfile::RecordVehicleArrest(std::uint32_t key, float heat)
{
    if (!m_bInstalled)
    {
        return 0u;
    }
    bool changed = false;
    std::uint32_t awarded = 0u;
    EnterCriticalSection(&m_lock);
    if (m_bActivePoliceProfile)
    {
        m_state.nTotalArrests = g_pGame->pCareer->pProgression->AddExperience(m_state.nTotalArrests, 1u);
        const auto reward = g_pGame->pCareer->pProgression->ArrestExperience(heat);
        const auto previousExperience = m_state.nExperience;
        AwardExperienceLocked(reward);
        awarded = m_state.nExperience - previousExperience;
        static constexpr std::size_t kLineCapacity = 192;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "Police arrest XP: awarded=%lu total=%lu serviceBin=%u",
            static_cast<unsigned long>(awarded),
            static_cast<unsigned long>(m_state.nExperience),
            static_cast<unsigned>(m_state.ServiceBin())
        );
        Log(line);
        ++m_state.nProgressGeneration;
        changed = true;
        SVehicleArrests* slot = nullptr;
        for (auto& entry : m_state.vehicleArrests)
        {
            if (entry.key == key)
            {
                slot = &entry;
                break;
            }
            if (!slot && entry.key == game::car_record::InvalidKey)
            {
                slot = &entry;
            }
        }
        if (key != game::car_record::InvalidKey && slot && slot->count != UINT32_MAX)
        {
            slot->key = key;
            ++slot->count;
            changed = true;
        }
    }
    LeaveCriticalSection(&m_lock);
    if (changed && !FlushActive())
    {
        Log("Police arrest XP is live but its sidecar flush failed");
    }
    return awarded;
}

void CPoliceCareerProfile::ClearVehicleArrests(std::uint32_t key)
{
    if (!m_bInstalled || key == game::car_record::InvalidKey)
    {
        return;
    }
    bool changed = false;
    EnterCriticalSection(&m_lock);
    if (m_bActivePoliceProfile)
    {
        for (auto& entry : m_state.vehicleArrests)
        {
            if (entry.key == key)
            {
                entry = {};
                changed = true;
                break;
            }
        }
    }
    LeaveCriticalSection(&m_lock);
    if (changed)
    {
        FlushActive();
    }
}

CPoliceCareerProfile::SPhoneMessage* CPoliceCareerProfile::PromotionMessage(std::size_t index)
{
    if (!HasActivePoliceProfile() || index >= m_state.promotionMessages.size())
    {
        return nullptr;
    }
    auto& message = m_state.promotionMessages[index];
    message.id = static_cast<std::uint8_t>(kFirstPromotionMessageId + index);
    return &message;
}

std::uint32_t CPoliceCareerProfile::ActiveIdentity() const
{
    if (!m_bInstalled)
    {
        return 0u;
    }
    EnterCriticalSection(&m_lock);
    const auto identity = m_bActivePoliceProfile
                              ? StateChecksum(m_szActiveNativePath, lstrlenA(m_szActiveNativePath))
                              : 0u;
    LeaveCriticalSection(&m_lock);
    return identity;
}

bool CPoliceCareerProfile::IsNativeProfilePath(const char* szPath)
{
    if (!szPath || szPath[0] == '\0')
    {
        return false;
    }
    const char* const szFile = LastPathPart(szPath);
    if (!szFile || szFile[0] == '\0' || std::strchr(szFile, '.') != nullptr)
    {
        return false;
    }

    char szParent[MAX_PATH]{};
    char szGrandParent[MAX_PATH]{};
    if (!CopyParentPath(szPath, szParent, sizeof(szParent)) || !CopyParentPath(
            szParent,
            szGrandParent,
            sizeof(szGrandParent)
        ))
    {
        return false;
    }
    const char* const szProfileDirectory = LastPathPart(szParent);
    const char* const szSaveDirectory = LastPathPart(szGrandParent);
    return szProfileDirectory && szSaveDirectory && lstrcmpiA(szFile, szProfileDirectory) == 0 && lstrcmpiA(
               szSaveDirectory,
               "NFS Most Wanted"
           ) == 0;
}

bool CPoliceCareerProfile::BuildSidecarPath(const char* szNativePath, char* szSidecarPath, std::size_t nSidecarPathSize)
{
    if (!szNativePath || !szSidecarPath || nSidecarPathSize == 0u)
    {
        return false;
    }
    const std::size_t nNativeLength = std::strlen(szNativePath);
    constexpr std::size_t nSuffixLength = sizeof(kSidecarSuffix) - 1u;
    if (nNativeLength + nSuffixLength + 1u > nSidecarPathSize)
    {
        return false;
    }
    std::memcpy(szSidecarPath, szNativePath, nNativeLength);
    std::memcpy(szSidecarPath + nNativeLength, kSidecarSuffix, nSuffixLength + 1u);
    return true;
}

HANDLE WINAPI CPoliceCareerProfile::HookCreateFileA(
    LPCSTR szFileName,
    DWORD nDesiredAccess,
    DWORD nShareMode,
    LPSECURITY_ATTRIBUTES pSecurity,
    DWORD nCreationDisposition,
    DWORD nFlags,
    HANDLE hTemplateFile
)
{
    return s_pInstance
               ? s_pInstance->OnCreateFileA(
                   szFileName,
                   nDesiredAccess,
                   nShareMode,
                   pSecurity,
                   nCreationDisposition,
                   nFlags,
                   hTemplateFile
               )
               : INVALID_HANDLE_VALUE;
}

BOOL WINAPI CPoliceCareerProfile::HookCloseHandle(HANDLE hObject)
{
    return s_pInstance ? s_pInstance->OnCloseHandle(hObject) : FALSE;
}

HANDLE CPoliceCareerProfile::OnCreateFileA(
    LPCSTR szFileName,
    DWORD nDesiredAccess,
    DWORD nShareMode,
    LPSECURITY_ATTRIBUTES pSecurity,
    DWORD nCreationDisposition,
    DWORD nFlags,
    HANDLE hTemplateFile
)
{
    const HANDLE hFile = m_pCreateFileA
                             ? m_pCreateFileA(
                                 szFileName,
                                 nDesiredAccess,
                                 nShareMode,
                                 pSecurity,
                                 nCreationDisposition,
                                 nFlags,
                                 hTemplateFile
                             )
                             : INVALID_HANDLE_VALUE;
    if (hFile != INVALID_HANDLE_VALUE && (nDesiredAccess & (GENERIC_READ | GENERIC_WRITE)) != 0u && IsNativeProfilePath(
            szFileName
        ))
    {
        TrackFile(hFile, szFileName, nDesiredAccess);
    }
    return hFile;
}

BOOL CPoliceCareerProfile::OnCloseHandle(HANDLE hObject)
{
    STrackedFile tracked{};
    const bool bTracked = TakeTrackedFile(hObject, tracked);
    const BOOL bClosed = m_pCloseHandle ? m_pCloseHandle(hObject) : FALSE;
    if (bTracked)
    {
        ObserveClosedNativeFile(tracked, bClosed != FALSE);
    }
    return bClosed;
}

void CPoliceCareerProfile::TrackFile(HANDLE hFile, const char* szPath, DWORD nDesiredAccess)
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
        lstrcpynA(pSlot->szPath, szPath, sizeof(pSlot->szPath));
    }
    LeaveCriticalSection(&m_lock);
}

bool CPoliceCareerProfile::TakeTrackedFile(HANDLE hFile, STrackedFile& tracked)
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

void CPoliceCareerProfile::ObserveClosedNativeFile(const STrackedFile& tracked, bool bCloseSucceeded)
{
    if (!bCloseSucceeded)
    {
        return;
    }
    RememberNativeProfilePath(tracked.szPath);
    bool bActivePath = false;
    EnterCriticalSection(&m_lock);
    bActivePath = m_bActivePoliceProfile && EqualPath(tracked.szPath, m_szActiveNativePath);
    LeaveCriticalSection(&m_lock);
    if ((tracked.nDesiredAccess & GENERIC_WRITE) != 0u && bActivePath)
    {
        FlushActive();
        Log("Police Career sidecar synchronized after native profile save");
    }
}

void CPoliceCareerProfile::RememberNativeProfilePath(const char* szNativePath)
{
    if (!IsNativeProfilePath(szNativePath))
    {
        return;
    }
    EnterCriticalSection(&m_lock);
    std::array<char, MAX_PATH>* pEmpty = nullptr;
    for (auto& path : m_observedProfilePaths)
    {
        if (path[0] != '\0' && EqualPath(path.data(), szNativePath))
        {
            LeaveCriticalSection(&m_lock);
            return;
        }
        if (!pEmpty && path[0] == '\0')
        {
            pEmpty = &path;
        }
    }
    if (pEmpty)
    {
        lstrcpynA(pEmpty->data(), szNativePath, static_cast<int>(pEmpty->size()));
    }
    LeaveCriticalSection(&m_lock);
}

bool CPoliceCareerProfile::FindObservedProfilePath(
    const char* szProfileName,
    char* szNativePath,
    std::size_t nNativePathSize
) const
{
    if (!szProfileName || !szNativePath || nNativePathSize == 0u)
    {
        return false;
    }
    bool bFound = false;
    EnterCriticalSection(&m_lock);
    for (const auto& path : m_observedProfilePaths)
    {
        if (path[0] != '\0' && lstrcmpiA(LastPathPart(path.data()), szProfileName) == 0)
        {
            lstrcpynA(szNativePath, path.data(), static_cast<int>(nNativePathSize));
            bFound = true;
            break;
        }
    }
    LeaveCriticalSection(&m_lock);
    return bFound;
}

bool CPoliceCareerProfile::DiscoverNativeProfilePath(
    const char* szProfileName,
    char* szNativePath,
    std::size_t nNativePathSize
)
{
    if (!szProfileName || szProfileName[0] == '\0' || !szNativePath || nNativePathSize == 0u)
    {
        return false;
    }
    char szUserProfile[MAX_PATH]{};
    const DWORD nUserProfileLength = GetEnvironmentVariableA("USERPROFILE", szUserProfile, sizeof(szUserProfile));
    if (nUserProfileLength == 0u || nUserProfileLength >= sizeof(szUserProfile))
    {
        return false;
    }
    constexpr const char* kDocumentDirectories[] = {"Documents", "My Documents"};
    for (const char* szDocuments : kDocumentDirectories)
    {
        const std::size_t nRequired = std::strlen(szUserProfile) + std::strlen(szDocuments) + (
                                          kHexDigitsPerProfileNameByte * std::strlen(szProfileName)) + sizeof(
                                          "\\\\NFS Most Wanted\\\\");
        if (nRequired > nNativePathSize)
        {
            continue;
        }
        lstrcpynA(szNativePath, szUserProfile, static_cast<int>(nNativePathSize));
        lstrcatA(szNativePath, "\\");
        lstrcatA(szNativePath, szDocuments);
        lstrcatA(szNativePath, "\\NFS Most Wanted\\");
        lstrcatA(szNativePath, szProfileName);
        lstrcatA(szNativePath, "\\");
        lstrcatA(szNativePath, szProfileName);
        const DWORD nAttributes = GetFileAttributesA(szNativePath);
        if (nAttributes != INVALID_FILE_ATTRIBUTES && (nAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0u &&
            IsNativeProfilePath(szNativePath))
        {
            return true;
        }
    }
    szNativePath[0] = '\0';
    return false;
}

bool CPoliceCareerProfile::ActivateNativeProfile(const char* szNativePath)
{
    EnterCriticalSection(&m_lock);
    const bool bAlreadyActive = m_bActivePoliceProfile && EqualPath(m_szActiveNativePath, szNativePath);
    LeaveCriticalSection(&m_lock);
    if (bAlreadyActive)
    {
        return true;
    }

    SNativeFingerprint fingerprint{};
    SState state{};
    const bool bFingerprint = FingerprintNativeFile(szNativePath, fingerprint);
    const bool bPolice = bFingerprint && ReadSidecar(szNativePath, fingerprint, state);

    EnterCriticalSection(&m_lock);
    lstrcpynA(m_szActiveNativePath, szNativePath, sizeof(m_szActiveNativePath));
    m_bActivePoliceProfile = bPolice;
    if (bPolice)
    {
        m_state = state;
    }
    LeaveCriticalSection(&m_lock);

    if (bPolice)
    {
        Log("Police Career sidecar matched the active native profile");
    }
    return bPolice;
}

bool CPoliceCareerProfile::CreatePoliceProfile(const char* szNativePath)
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
    lstrcpynA(m_szActiveNativePath, szNativePath, sizeof(m_szActiveNativePath));
    m_state = state;
    m_bActivePoliceProfile = true;
    LeaveCriticalSection(&m_lock);
    Log("Police branch state created beside the native save");
    return true;
}

bool CPoliceCareerProfile::ReadSidecar(
    const char* szNativePath,
    const SNativeFingerprint& fingerprint,
    SState& state
) const
{
    char szSidecarPath[MAX_PATH]{};
    if (!BuildSidecarPath(szNativePath, szSidecarPath, sizeof(szSidecarPath)))
    {
        return false;
    }
    HANDLE hFile = CreateFileA(
        szSidecarPath,
        GENERIC_READ,
        FILE_SHARE_READ,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );
    if (hFile == INVALID_HANDLE_VALUE)
    {
        return false;
    }
    union SFileBuffer
    {
        SLegacySidecarFile legacy;
        SCarIsolationSidecarFile carIsolation;
        SSidecarFile current;
        SPhoneSidecarFile phone;
        SVehicleSidecarFile vehicles;
        SExperienceSidecarFile experience;
        SModelFleetSidecarFile modelFleet;
    } file{};
    const DWORD nFileSize = GetFileSize(hFile, nullptr);
    DWORD nRead = 0u;
    const bool bKnownSize = nFileSize == sizeof(SLegacySidecarFile) || nFileSize == sizeof(SCarIsolationSidecarFile) ||
                            nFileSize == sizeof(SSidecarFile) || nFileSize == sizeof(SPhoneSidecarFile) || nFileSize ==
                            sizeof(SVehicleSidecarFile) || nFileSize == sizeof(SExperienceSidecarFile) || nFileSize ==
                            sizeof(SModelFleetSidecarFile);
    const bool bRead = bKnownSize && ReadFile(hFile, &file, nFileSize, &nRead, nullptr) != FALSE;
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
        if (legacy.nMagic != kSidecarMagic || legacy.nVersion != kLegacySidecarVersion || legacy.nSize != sizeof(legacy)
            || legacy.nNativeIdentity != fingerprint.nIdentity || legacy.nNativeFileSize != fingerprint.nFileSize ||
            nChecksum != StateChecksum(&legacy, sizeof(legacy)))
        {
            return false;
        }
        state.nCurrentBin = legacy.nCurrentBin;
        state.nClosedCases = legacy.nClosedCases;
        state.nCompletedOperations = legacy.nCompletedOperations;
        state.nServicePoints = legacy.nServicePoints;
        state.nSelectedServiceCar = legacy.nSelectedServiceCar;
        state.nSelectedRacerCar = game::car_record::InvalidKey;
        state.nExperience = std::max(state.nServicePoints, LegacyRankExperience(state.nCurrentBin));
        g_pGame->pCareer->pCampaign->Normalize(state);
        state.nShownFleetNotificationMask = g_pGame->pCareer->pFleet->UnlockedVehicleMask(state.ServiceBin());
        state.nPendingFleetNotificationMask = 0u;
        Log("Police Career loaded a v1 sidecar; campaign migration is pending");
        return true;
    }

    if (nFileSize == sizeof(SCarIsolationSidecarFile))
    {
        auto& previous = file.carIsolation;
        const std::uint32_t nChecksum = previous.nChecksum;
        previous.nChecksum = 0u;
        if (previous.nMagic != kSidecarMagic || previous.nVersion != kCarIsolationSidecarVersion || previous.nSize !=
            sizeof(previous) || previous.nNativeIdentity != fingerprint.nIdentity || previous.nNativeFileSize !=
            fingerprint.nFileSize || nChecksum != StateChecksum(&previous, sizeof(previous)))
        {
            return false;
        }
        state.nCurrentBin = previous.nCurrentBin;
        state.nClosedCases = previous.nClosedCases;
        state.nCompletedOperations = previous.nCompletedOperations;
        state.nServicePoints = previous.nServicePoints;
        state.nSelectedServiceCar = previous.nSelectedServiceCar;
        state.nSelectedRacerCar = previous.nSelectedRacerCar;
        state.nExperience = std::max(state.nServicePoints, LegacyRankExperience(state.nCurrentBin));
        g_pGame->pCareer->pCampaign->Normalize(state);
        state.nShownFleetNotificationMask = g_pGame->pCareer->pFleet->UnlockedVehicleMask(state.ServiceBin());
        state.nPendingFleetNotificationMask = 0u;
        Log("Police Career loaded a v2 sidecar; operation migration is pending");
        return true;
    }

    auto& current = file.current;
    const bool modelFleetVersion = current.nVersion == kModelFleetSidecarVersion;
    const bool experienceVersion = current.nVersion == kExperienceSidecarVersion || modelFleetVersion;
    const bool vehicleVersion = current.nVersion == kVehicleSidecarVersion || experienceVersion;
    const bool phoneVersion = current.nVersion == kPhoneSidecarVersion || vehicleVersion;
    const std::uint32_t nChecksum = modelFleetVersion
                                        ? file.modelFleet.nChecksum
                                        : experienceVersion
                                        ? file.experience.nChecksum
                                        : vehicleVersion
                                        ? file.vehicles.nChecksum
                                        : phoneVersion
                                        ? file.phone.nChecksum
                                        : current.nChecksum;
    if (modelFleetVersion)
    {
        file.modelFleet.nChecksum = 0u;
    }
    if (experienceVersion)
    {
        file.experience.nChecksum = 0u;
    }
    current.nChecksum = 0u;
    if (phoneVersion)
    {
        file.phone.nChecksum = 0u;
    }
    if (vehicleVersion)
    {
        file.vehicles.nChecksum = 0u;
    }
    if (current.nMagic != kSidecarMagic || (current.nVersion != kCampaignSidecarVersion && current.nVersion !=
                                            kSidecarVersion && !phoneVersion) || current.nSize != nFileSize || nFileSize
        != (modelFleetVersion
                ? sizeof(SModelFleetSidecarFile)
                : experienceVersion
                ? sizeof(SExperienceSidecarFile)
                : vehicleVersion
                ? sizeof(SVehicleSidecarFile)
                : phoneVersion
                ? sizeof(SPhoneSidecarFile)
                : sizeof(current)) || current.nNativeIdentity != fingerprint.nIdentity || current.nNativeFileSize !=
        fingerprint.nFileSize || nChecksum != StateChecksum(&file, nFileSize))
    {
        return false;
    }
    state.nCurrentBin = current.nCurrentBin;
    state.nClosedCases = current.nClosedCases;
    state.nCompletedOperations = current.nCompletedOperations;
    state.nServicePoints = current.nServicePoints;
    state.nSelectedServiceCar = current.nSelectedServiceCar;
    state.nSelectedRacerCar = current.nSelectedRacerCar;
    std::copy(
        std::begin(current.nCompletedOperationMasks),
        std::end(current.nCompletedOperationMasks),
        state.nCompletedOperationMasks.begin()
    );
    std::copy(
        std::begin(current.nBestOperationRatings),
        std::end(current.nBestOperationRatings),
        state.nBestOperationRatings.begin()
    );
    state.nCompletedWarrantMask = current.nCompletedWarrantMask;
    state.nTotalArrests = current.nTotalArrests;
    state.nEscapedSuspects = current.nEscapedSuspects;
    state.nProgressGeneration = current.nProgressGeneration;
    state.nCampaignCompleted = current.nCampaignCompleted;
    if (phoneVersion)
    {
        for (std::size_t i = 0; i < state.promotionMessages.size(); ++i)
        {
            const auto& message = file.phone.messages[i];
            if (message.id != kInvalidPhoneMessageId && message.id != kFirstPromotionMessageId + i)
            {
                return false;
            }
            state.promotionMessages[i] = message;
        }
    }
    if (vehicleVersion)
    {
        for (std::size_t i = 0; i < state.vehicleArrests.size(); ++i)
        {
            const auto& entry = file.vehicles.vehicles[i];
            if (entry.key == game::car_record::InvalidKey && entry.count != 0u)
            {
                return false;
            }
            for (std::size_t j = 0; j < i; ++j)
            {
                if (entry.key != game::car_record::InvalidKey && state.vehicleArrests[j].key == entry.key)
                {
                    return false;
                }
            }
            state.vehicleArrests[i] = entry;
        }
    }
    state.nExperience = experienceVersion
                            ? file.experience.nExperience
                            : std::max(state.nServicePoints, LegacyRankExperience(state.nCurrentBin));
    g_pGame->pCareer->pCampaign->Normalize(state);
    if (current.nVersion == kCampaignSidecarVersion)
    {
        state.nShownFleetNotificationMask = g_pGame->pCareer->pFleet->UnlockedVehicleMask(state.ServiceBin());
        state.nPendingFleetNotificationMask = 0u;
        Log("Police Career loaded a v3 sidecar; fleet notification migration is pending");
    }
    else
    {
        const std::uint16_t nKnownFleet = g_pGame->pCareer->pFleet->UnlockedVehicleMask(state.ServiceBin());
        state.nShownFleetNotificationMask = static_cast<std::uint16_t>((modelFleetVersion
                                                                            ? file.modelFleet.
                                                                            nShownFleetNotificationMask
                                                                            : current.nShownFleetNotificationMask) &
                                                                       nKnownFleet);
        state.nShownFleetNotificationMask |= kStarterFleetNotificationMask;
        state.nPendingFleetNotificationMask = static_cast<std::uint16_t>((modelFleetVersion
                                                                              ? file.modelFleet.
                                                                              nPendingFleetNotificationMask
                                                                              : current.nPendingFleetNotificationMask) &
                                                                         nKnownFleet & ~state.
                                                                         nShownFleetNotificationMask);
    }
    if (!phoneVersion)
    {
        // Keep notifications which were pending in a v4 save, without
        // replaying promotions already acknowledged by the old garage dialog.
        for (std::size_t i = 1u; i < g_pGame->pCareer->pFleet->Vehicles().size(); ++i)
        {
            if (!(state.nPendingFleetNotificationMask & (1u << i)))
            {
                continue;
            }
            const auto unlockBin = g_pGame->pCareer->pFleet->Vehicles()[i].unlockAtBin;
            if (unlockBin > kPromotionFirstBin)
            {
                continue;
            }
            const auto index = kPromotionFirstBin - unlockBin;
            state.promotionMessages[index] = {
                static_cast<std::uint8_t>(kFirstPromotionMessageId + index),
                kPhoneMessagePending,
                0u
            };
        }
    }
    return true;
}

bool CPoliceCareerProfile::WriteSidecar(
    const char* szNativePath,
    const SNativeFingerprint& fingerprint,
    const SState& state
) const
{
    char szSidecarPath[MAX_PATH]{};
    char szTemporaryPath[MAX_PATH]{};
    if (!BuildSidecarPath(szNativePath, szSidecarPath, sizeof(szSidecarPath)) || lstrlenA(szSidecarPath) +
        kTemporaryPathReserve >= MAX_PATH)
    {
        return false;
    }
    lstrcpynA(szTemporaryPath, szSidecarPath, sizeof(szTemporaryPath));
    lstrcatA(szTemporaryPath, ".new");

    SModelFleetSidecarFile modelFleet{};
    auto& experience = modelFleet.previous;
    auto& vehicles = experience.previous;
    auto& phone = vehicles.previous;
    auto& file = phone.previous;
    file.nVersion = kModelFleetSidecarVersion;
    file.nSize = static_cast<std::uint16_t>(sizeof(modelFleet));
    file.nNativeIdentity = fingerprint.nIdentity;
    file.nNativeFileSize = fingerprint.nFileSize;
    file.nCurrentBin = state.nCurrentBin;
    file.nClosedCases = state.nClosedCases;
    file.nCompletedOperations = state.nCompletedOperations;
    file.nServicePoints = state.nServicePoints;
    file.nSelectedServiceCar = state.nSelectedServiceCar;
    file.nSelectedRacerCar = state.nSelectedRacerCar;
    std::copy(
        state.nCompletedOperationMasks.begin(),
        state.nCompletedOperationMasks.end(),
        std::begin(file.nCompletedOperationMasks)
    );
    std::copy(
        state.nBestOperationRatings.begin(),
        state.nBestOperationRatings.end(),
        std::begin(file.nBestOperationRatings)
    );
    file.nCompletedWarrantMask = state.nCompletedWarrantMask;
    file.nTotalArrests = state.nTotalArrests;
    file.nEscapedSuspects = state.nEscapedSuspects;
    file.nProgressGeneration = state.nProgressGeneration;
    file.nCampaignCompleted = state.nCampaignCompleted;
    file.nPendingFleetNotificationMask = static_cast<std::uint8_t>(state.nPendingFleetNotificationMask);
    modelFleet.nPendingFleetNotificationMask = state.nPendingFleetNotificationMask;
    file.nShownFleetNotificationMask = static_cast<std::uint8_t>(state.nShownFleetNotificationMask);
    modelFleet.nShownFleetNotificationMask = state.nShownFleetNotificationMask;
    file.nChecksum = 0u;
    std::copy(state.promotionMessages.begin(), state.promotionMessages.end(), std::begin(phone.messages));
    std::copy(state.vehicleArrests.begin(), state.vehicleArrests.end(), std::begin(vehicles.vehicles));
    experience.nExperience = state.nExperience;
    modelFleet.nChecksum = StateChecksum(&modelFleet, sizeof(modelFleet));

    HANDLE hFile = CreateFileA(
        szTemporaryPath,
        GENERIC_WRITE,
        0u,
        nullptr,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );
    if (hFile == INVALID_HANDLE_VALUE)
    {
        return false;
    }
    DWORD nWritten = 0u;
    const bool bWritten = WriteFile(hFile, &modelFleet, sizeof(modelFleet), &nWritten, nullptr) != FALSE && nWritten ==
                          sizeof(modelFleet) && FlushFileBuffers(hFile) != FALSE;
    CloseHandle(hFile);
    if (!bWritten)
    {
        DeleteFileA(szTemporaryPath);
        return false;
    }
    if (!MoveFileExA(szTemporaryPath, szSidecarPath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
        DeleteFileA(szTemporaryPath);
        return false;
    }
    return true;
}

bool CPoliceCareerProfile::FingerprintNativeFile(const char* szNativePath, SNativeFingerprint& fingerprint)
{
    HANDLE hFile = CreateFileA(
        szNativePath,
        GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );
    if (hFile == INVALID_HANDLE_VALUE)
    {
        return false;
    }
    LARGE_INTEGER nSize{};
    const bool bRead = GetFileSizeEx(hFile, &nSize) != FALSE && nSize.QuadPart >= kMinimumNativeProfileSize && nSize.
                       QuadPart <= kMaximumNativeProfileSize;
    CloseHandle(hFile);
    if (!bRead)
    {
        return false;
    }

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
        const unsigned char nCharacter = static_cast<unsigned char>(*p);
        const std::uint8_t nUpper = static_cast<std::uint8_t>(nCharacter >= 'a' && nCharacter <= 'z'
                                                                  ? nCharacter - ('a' - 'A')
                                                                  : nCharacter);
        mix(&nUpper, 1u);
    }
    const std::uint32_t nFileSize = static_cast<std::uint32_t>(nSize.QuadPart);
    mix(reinterpret_cast<const std::uint8_t*>(&nFileSize), sizeof(nFileSize));
    fingerprint.nIdentity = nHash;
    fingerprint.nFileSize = nFileSize;
    return true;
}

std::uint32_t CPoliceCareerProfile::StateChecksum(const void* pData, std::size_t nSize)
{
    const auto* pBytes = static_cast<const std::uint8_t*>(pData);
    std::uint32_t nHash = kChecksumOffsetBasis;
    for (std::size_t i = 0u; i < nSize; ++i)
    {
        nHash ^= pBytes[i];
        nHash *= kChecksumPrime;
    }
    return nHash;
}

void CPoliceCareerProfile::Log(const char* szMessage) const
{
    if (m_pLog && szMessage)
    {
        m_pLog(szMessage);
    }
}

void CPoliceCareerProfile::AwardExperienceLocked(std::uint32_t reward)
{
    const auto previousBin = m_state.ServiceBin();
    m_state.nExperience = g_pGame->pCareer->pProgression->AddExperience(m_state.nExperience, reward);
    const auto currentBin = m_state.ServiceBin();
    for (const auto& rank : g_pGame->pCareer->pProgression->Ranks())
    {
        if (rank.entryBin >= previousBin || rank.entryBin < currentBin)
        {
            continue;
        }
        const auto index = kPromotionFirstBin - rank.entryBin;
        auto& message = m_state.promotionMessages[index];
        if (message.id == kInvalidPhoneMessageId || message.flags == 0u)
        {
            message = {static_cast<std::uint8_t>(kFirstPromotionMessageId + index), kPhoneMessagePending, 0u};
        }
    }
    m_state.nPendingFleetNotificationMask |= static_cast<std::uint16_t>(
        g_pGame->pCareer->pFleet->NewlyUnlockedVehicleMask(previousBin, currentBin) & ~m_state.
        nShownFleetNotificationMask);
}

CPoliceCareerProfile* CPoliceCareerProfile::s_pInstance = nullptr;
} // namespace cpa::career
