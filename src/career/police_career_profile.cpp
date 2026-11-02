#include "career/police_career_profile.hpp"
#include "platform/logger.hpp"
#include "career/police_profile_codec.hpp"
#include "core/serializer.hpp"
#include "game/game.hpp"
#include "career/career_constants.hpp"
#include "platform/mw05/constants.hpp"

#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>

#include "career/police_fleet.hpp"
#include "platform/game_memory.hpp"
#include "career/police_profile_storage.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::career
{
namespace
{
bool IsSamePath(const char* pLeft, const char* pRight)
{
    return pLeft && pRight && lstrcmpiA(pLeft, pRight) == 0;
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
    NFSLog("Police Career native profile persistence hook installed");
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

CPoliceCareerProfile::SState CPoliceCareerProfile::GetState() const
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
    char path[MAX_PATH]{};
    return ResolveActiveNativePath(path, sizeof(path)) && ActivateNativeProfile(path);
}

bool CPoliceCareerProfile::ResolveActiveNativePath(char* path, std::size_t capacity)
{
    if (!m_bInstalled || !path || capacity < MAX_PATH)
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
    auto* const pUserProfile = game::GetField<std::uint8_t*>(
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
    if (!m_profileFiles.FindObservedProfilePath(szProfileName, szNativePath, sizeof(szNativePath)) && !
        NativeProfileFiles::DiscoverNativeProfilePath(szProfileName, szNativePath, sizeof(szNativePath)))
    {
        return false;
    }
    m_profileFiles.RememberNativeProfilePath(szNativePath);

    lstrcpynA(path, szNativePath, static_cast<int>(capacity));
    return true;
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
        NFSLogError("Police branch could not resolve the active native profile");
        return false;
    }
    const bool bCreated = CreatePoliceProfile(szNativePath);
    if (bCreated)
    {
        NFSLog("Police branch initialized inside the active player profile");
    }
    return bCreated;
}

bool CPoliceCareerProfile::RememberFleetModels(const std::vector<SKnownFleetModel>& models)
{
    if (!m_bInstalled)
        return false;
    bool changed = false;
    bool valid = true;
    EnterCriticalSection(&m_lock);
    const auto previous = m_state.knownFleetModels;
    auto entries = previous;
    if (!m_bActivePoliceProfile)
        valid = false;
    for (const auto& model : models)
    {
        if (!model.key || model.slot >= kPoliceFleetVehicleCount)
        {
            valid = false;
            break;
        }
        auto found = std::find_if(
            entries.begin(),
            entries.end(),
            [&](const auto& entry)
            {
                return entry.key == model.key;
            }
        );
        if (found != entries.end())
        {
            if (found->slot != model.slot)
            {
                valid = false;
                break;
            }
            continue;
        }
        found = std::find_if(
            entries.begin(),
            entries.end(),
            [](const auto& entry)
            {
                return entry.key == 0;
            }
        );
        if (found == entries.end())
        {
            valid = false;
            break;
        }
        *found = model;
        changed = true;
    }
    if (valid && changed)
        m_state.knownFleetModels = entries;
    LeaveCriticalSection(&m_lock);
    if (!valid)
    {
        NFSLogError("Police fleet registry conflict or capacity exhausted");
        return false;
    }
    if (!changed || FlushActive())
        return true;
    EnterCriticalSection(&m_lock);
    m_state.knownFleetModels = previous;
    LeaveCriticalSection(&m_lock);
    return false;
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
    std::uint32_t expectedProfile,
    std::uint64_t raceInterval,
    bool bVictory,
    std::uint8_t nArrests,
    std::uint8_t nEscapedSuspects,
    std::uint32_t nCashReward,
    std::uint8_t nBlacklistOpponentBin,
    bool bBossSeriesCompleted)
{
    PoliceCampaignResult result{};
    PoliceCareerProgressEvent progress{};
    if (!m_bInstalled)
    {
        return result;
    }
    EnterCriticalSection(&m_lock);
    if (m_bActivePoliceProfile && expectedProfile != 0 && raceInterval > m_lastRecordedRaceInterval
        && expectedProfile == CalculateStateChecksum(m_szActiveNativePath, lstrlenA(m_szActiveNativePath)))
    {
        // Reserve before publication/listeners; reentrant or late callbacks cannot award twice.
        m_lastRecordedRaceInterval = raceInterval;
        const auto rewardCaseBin = m_state.nCurrentBin;
        result = g_pGame->pCareer->pCampaign->RecordRaceResult(
            m_state,
            bVictory,
            nArrests,
            nEscapedSuspects,
            nBlacklistOpponentBin,
            bBossSeriesCompleted
        );
        // Completion XP also applies after the last story case, and on replays.
        const auto experienceReward = bVictory ? g_pGame->pCareer->pProgression->GetRaceExperience(nCashReward) : 0u;
        if (experienceReward != 0u)
        {
            AwardExperienceLocked(experienceReward, rewardCaseBin);
            result.nAwardedExperience = experienceReward;
            result.bChanged = true;
            ++m_state.nProgressGeneration;
        }
    }
    if (result.bChanged)
    {
        progress = CaptureProgressLocked();
    }
    LeaveCriticalSection(&m_lock);
    if (result.bChanged)
    {
        PersistAndNotifyProgress(progress, "Police Career result is live but its sidecar flush failed");
    }
    return result;
}

bool CPoliceCareerProfile::GetPendingFleetNotification(std::size_t& nFleetIndex) const
{
    if (!m_bInstalled)
    {
        return false;
    }
    std::uint16_t nPending = 0u;
    EnterCriticalSection(&m_lock);
    if (m_bActivePoliceProfile)
    {
        nPending = static_cast<std::uint16_t>(m_state.nPendingFleetNotificationMask &
                                              PoliceFleetProgression::GetAvailableVehicleMask() & ~m_state.
                                              nShownFleetNotificationMask);
    }
    LeaveCriticalSection(&m_lock);
    for (std::size_t index = 1u; index < g_pGame->pCareer->pFleet->GetVehicles().size(); ++index)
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
    if (!m_bInstalled || nFleetIndex >= g_pGame->pCareer->pFleet->GetVehicles().size())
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
        NFSLogError("Police fleet notification was acknowledged but its sidecar flush failed");
    }
    return true;
}

bool CPoliceCareerProfile::FlushActive()
{
    const ScopedCriticalSection saveGuard(m_saveLock);
    SaveSnapshot snapshot;
    if (!CaptureSaveSnapshot(snapshot))
    {
        return false;
    }
    SNativeFingerprint fingerprint{};
    return PoliceProfileStorage::FingerprintNativeFile(snapshot.nativePath, fingerprint) &&
           PoliceProfileStorage::WriteSidecar(snapshot.nativePath, fingerprint, snapshot.state);
}

bool CPoliceCareerProfile::CaptureSaveSnapshot(SaveSnapshot& snapshot) const
{
    EnterCriticalSection(&m_lock);
    const bool bActive = m_bActivePoliceProfile;
    if (bActive)
    {
        lstrcpynA(snapshot.nativePath, m_szActiveNativePath, sizeof(snapshot.nativePath));
        snapshot.state = m_state;
    }
    LeaveCriticalSection(&m_lock);
    return bActive && snapshot.nativePath[0] != '\0';
}

std::uint32_t CPoliceCareerProfile::GetVehicleArrests(std::uint32_t key) const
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
    PoliceCareerProgressEvent progress{};
    EnterCriticalSection(&m_lock);
    if (m_bActivePoliceProfile)
    {
        m_state.nTotalArrests = g_pGame->pCareer->pProgression->AddExperience(m_state.nTotalArrests, 1u);
        const auto reward = g_pGame->pCareer->pProgression->GetArrestExperience(heat);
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
            static_cast<unsigned>(m_state.GetServiceBin())
        );
        NFSLog(line);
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
    if (changed)
    {
        progress = CaptureProgressLocked();
    }
    LeaveCriticalSection(&m_lock);
    if (changed)
    {
        PersistAndNotifyProgress(progress, "Police arrest XP is live but its sidecar flush failed");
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

CPoliceCareerProfile::SPhoneMessage* CPoliceCareerProfile::GetPromotionMessage(std::size_t index)
{
    if (!HasActivePoliceProfile() || index >= m_state.promotionMessages.size())
    {
        return nullptr;
    }
    auto& message = m_state.promotionMessages[index];
    message.id = static_cast<std::uint8_t>(kFirstPromotionMessageId + index);
    return &message;
}

std::uint32_t CPoliceCareerProfile::GetActiveIdentity() const
{
    if (!m_bInstalled)
    {
        return 0u;
    }
    EnterCriticalSection(&m_lock);
    const auto identity = m_bActivePoliceProfile
                              ? CalculateStateChecksum(m_szActiveNativePath, lstrlenA(m_szActiveNativePath))
                              : 0u;
    LeaveCriticalSection(&m_lock);
    return identity;
}

bool CPoliceCareerProfile::TrackMilestone(std::uint8_t index)
{
    if (!m_bInstalled || (index >= PoliceMilestoneCount && index != 0xFFu))
    {
        return false;
    }
    EnterCriticalSection(&m_lock);
    const bool active = m_bActivePoliceProfile && !m_state.nCampaignCompleted;
    if (active)
    {
        m_state.nTrackedMilestone = index;
    }
    LeaveCriticalSection(&m_lock);
    if (active)
    {
        FlushActive();
    }
    return active;
}

std::uint8_t CPoliceCareerProfile::RecordMilestoneArrest(
    std::uint32_t identity,
    std::uint8_t bin,
    const PoliceMilestoneArrest& arrest
)
{
    if (!m_bInstalled || !identity)
    {
        return 0u;
    }
    EnterCriticalSection(&m_lock);
    const bool active = m_bActivePoliceProfile && m_state.nCurrentBin == bin && !m_state.nCampaignCompleted && identity
                        == CalculateStateChecksum(m_szActiveNativePath, lstrlenA(m_szActiveNativePath));
    const auto previousGeneration = m_state.nProgressGeneration;
    const auto completed = active ? PoliceCampaignDirector::RecordMilestoneArrest(m_state, arrest) : 0u;
    PoliceCareerProgressEvent progress{};
    if (active)
    {
        progress = CaptureProgressLocked(static_cast<std::uint8_t>(completed));
    }
    LeaveCriticalSection(&m_lock);
    if (active)
    {
        progress.persisted = FlushActive();
        if (progress.generation != previousGeneration)
        {
            NotifyProgress(progress);
        }
    }
    return static_cast<std::uint8_t>(completed);
}

bool CPoliceCareerProfile::IsNativeProfilePath(const char* szPath)
{
    return NativeProfileFiles::IsNativeProfilePath(szPath);
}

bool CPoliceCareerProfile::BuildSidecarPath(const char* szNativePath, char* szSidecarPath, std::size_t nSidecarPathSize)
{
    return PoliceProfileStorage::BuildSidecarPath(szNativePath, szSidecarPath, nSidecarPathSize);
}

PoliceCareerProgressEvent CPoliceCareerProfile::CaptureProgressLocked(std::uint8_t completedMilestones) const
{
    return {
        CalculateStateChecksum(m_szActiveNativePath, lstrlenA(m_szActiveNativePath)),
        m_state.nProgressGeneration,
        m_state.nExperience,
        m_state.GetServiceBin(),
        completedMilestones,
        false
    };
}

void CPoliceCareerProfile::PersistAndNotifyProgress(PoliceCareerProgressEvent progress, const char* failureMessage)
{
    // Called after releasing m_lock: disk I/O and listeners may reenter the profile.
    progress.persisted = FlushActive();
    if (!progress.persisted)
    {
        NFSLog(failureMessage);
    }
    NotifyProgress(progress);
}

void CPoliceCareerProfile::NotifyProgress(const PoliceCareerProgressEvent& event)
{
    m_listeners.NotifyListeners(
        [&event](IPoliceCareerListener& listener)
        {
            listener.OnPoliceCareerProgressChanged(event);
        }
    );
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
    if ((nDesiredAccess & GENERIC_WRITE) && IsNativeProfilePath(szFileName))
        g_pGame->pEquipmentProfile->OnNativeFileOpening(szFileName, true);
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
        m_profileFiles.TrackFile(hFile, szFileName, nDesiredAccess);
    }
    return hFile;
}

BOOL CPoliceCareerProfile::OnCloseHandle(HANDLE hObject)
{
    STrackedFile tracked{};
    const bool bTracked = m_profileFiles.TakeTrackedFile(hObject, tracked);
    const BOOL bClosed = m_pCloseHandle ? m_pCloseHandle(hObject) : FALSE;
    if (bTracked)
    {
        ObserveClosedNativeFile(tracked, bClosed != FALSE);
    }
    return bClosed;
}

void CPoliceCareerProfile::ObserveClosedNativeFile(const STrackedFile& tracked, bool bCloseSucceeded)
{
    if (!bCloseSucceeded)
    {
        return;
    }
    m_profileFiles.RememberNativeProfilePath(tracked.szPath);
    g_pGame->pEquipmentProfile->OnNativeFileClosed(tracked.szPath, (tracked.nDesiredAccess & GENERIC_WRITE) != 0u);
    bool bActivePath = false;
    EnterCriticalSection(&m_lock);
    bActivePath = m_bActivePoliceProfile && IsSamePath(tracked.szPath, m_szActiveNativePath);
    LeaveCriticalSection(&m_lock);
    if ((tracked.nDesiredAccess & GENERIC_WRITE) != 0u && bActivePath)
    {
        NFSLog(
            FlushActive()
                ? "Police Career sidecar synchronized after native profile save"
                : "Police Career sidecar synchronization failed after native profile save"
        );
    }
}

bool CPoliceCareerProfile::ActivateNativeProfile(const char* szNativePath)
{
    const ScopedCriticalSection saveGuard(m_saveLock);
    EnterCriticalSection(&m_lock);
    const bool bAlreadyActive = m_bActivePoliceProfile && IsSamePath(m_szActiveNativePath, szNativePath);
    LeaveCriticalSection(&m_lock);
    if (bAlreadyActive)
    {
        return true;
    }

    SNativeFingerprint fingerprint{};
    SState state{};
    const bool bFingerprint = PoliceProfileStorage::FingerprintNativeFile(szNativePath, fingerprint);
    const bool bPolice = bFingerprint && PoliceProfileStorage::ReadSidecar(szNativePath, fingerprint, state, m_pLog);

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
        NFSLog("Police Career sidecar matched the active native profile");
    }
    return bPolice;
}

bool CPoliceCareerProfile::CreatePoliceProfile(const char* szNativePath)
{
    const ScopedCriticalSection saveGuard(m_saveLock);
    SNativeFingerprint fingerprint{};
    if (!PoliceProfileStorage::FingerprintNativeFile(szNativePath, fingerprint))
    {
        NFSLogError("Police Career could not fingerprint the selected native profile");
        return false;
    }
    SState state{};
    if (!PoliceProfileStorage::WriteSidecar(szNativePath, fingerprint, state))
    {
        NFSLogError("Police Career could not create its profile sidecar");
        return false;
    }

    EnterCriticalSection(&m_lock);
    lstrcpynA(m_szActiveNativePath, szNativePath, sizeof(m_szActiveNativePath));
    m_state = state;
    m_bActivePoliceProfile = true;
    LeaveCriticalSection(&m_lock);
    NFSLog("Police branch state created beside the native save");
    return true;
}

std::uint32_t CPoliceCareerProfile::CalculateStateChecksum(const void* pData, std::size_t nSize)
{
    return PoliceProfileCodec::CalculateChecksum(pData, nSize);
}

void CPoliceCareerProfile::NFSLog(const char* szMessage) const
{
    if (m_pLog && szMessage)
    {
        m_pLog(szMessage);
    }
}

void CPoliceCareerProfile::AwardExperienceLocked(std::uint32_t reward, std::uint8_t caseBin)
{
    const auto caseIndex = PoliceCampaignDirector::GetCaseIndexForBin(caseBin ? caseBin : m_state.nCurrentBin);
    const auto oldExperience = m_state.nExperience;
    const auto previousBin = m_state.GetServiceBin();
    m_state.nExperience = g_pGame->pCareer->pProgression->AddExperience(m_state.nExperience, reward);
    if (caseIndex < PoliceCampaignCaseCount)
    {
        m_state.nCaseExperience[caseIndex] = g_pGame->pCareer->pProgression->AddExperience(
            m_state.nCaseExperience[caseIndex],
            m_state.nExperience - oldExperience
        );
    }
    const auto currentBin = m_state.GetServiceBin();
    for (const auto& rank : g_pGame->pCareer->pProgression->GetRanks())
    {
        if (rank.entryBin >= previousBin || rank.entryBin < currentBin)
        {
            continue;
        }
        const auto index = kPromotionFirstBin - rank.entryBin;
        auto& message = m_state.promotionMessages[index];
        if (message.id == kInvalidPhoneMessageId || message.flags == 0u)
        {
            message = {static_cast<std::uint8_t>(kFirstPromotionMessageId + index), nfs::PhoneMessage::Pending, 0u};
        }
    }
    m_state.nPendingFleetNotificationMask |= static_cast<std::uint16_t>(
        g_pGame->pCareer->pFleet->GetNewlyUnlockedVehicleMask(previousBin, currentBin) & ~m_state.
        nShownFleetNotificationMask);
}

CPoliceCareerProfile* CPoliceCareerProfile::s_pInstance = nullptr;
} // namespace cpa::career
