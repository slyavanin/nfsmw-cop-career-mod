#pragma once
#include "platform/sdk.hpp"
#include "career/native_profile_files.hpp"
#include "platform/logger.hpp"

#include "core/listeners.hpp"
#include "career/career_listener.hpp"

#include "career/career_constants.hpp"
#include "core/serializer.hpp"
#include "platform/critical_section.hpp"
#include "career/phone.hpp"

#include <NFSMODSDK/Game.MW05/Constants.h>

#include <windows.h>

#include <array>
#include <vector>
#include <cstddef>
#include <cstdint>

#include "career/police_campaign.hpp"
#include "career/police_career.hpp"

namespace cpa::career
{
// Binds Police Career state to the currently loaded native NFSMW profile.
// Racer and Police are two branches of one player profile; the versioned
// sidecar stores the Police branch identity and police-only counters.
class CPoliceCareerProfile final
{
public:
    using TLog = void (*)(const char* szMessage);

    // Native SMSDatum layout. Extended IDs [150,164] live in the Police
    // sidecar, leaving all 150 stock profile slots intact.
    using SPhoneMessage = nfs::PhoneMessage;

    static_assert(sizeof(SPhoneMessage) == 4u);

    struct SVehicleArrests final
    {
        std::uint32_t key = mw05::car_record::InvalidKey;
        std::uint32_t count = 0u;

        void Serialize(Serializer& ser)
        {
            ser.Value("key", key);
            ser.Value("count", count);
        }
    };

    static_assert(sizeof(SVehicleArrests) == 8u);

    static constexpr std::size_t kKnownFleetModelCount = 256;

    struct SKnownFleetModel
    {
        std::uint32_t key = 0;
        std::uint32_t slot = 0;

        void Serialize(Serializer& ser)
        {
            ser.Value("key", key);
            ser.Value("slot", slot);
        }
    };

    struct SState final : PoliceCampaignState
    {
        std::array<SKnownFleetModel, kKnownFleetModelCount> knownFleetModels{};
        std::uint32_t nExperience = 0u;

        std::uint8_t GetServiceBin() const
        {
            return PoliceCareerProgression::GetRankForExperience(nExperience).entryBin;
        }

        std::uint32_t nSelectedServiceCar = mw05::car_record::InvalidKey;
        // UserProfile::CurrentCar is shared by both branches. Keep the last
        // racer key here while Police Career temporarily owns that native
        // field, so returning to Career restores the exact purchased car.
        std::uint32_t nSelectedRacerCar = mw05::car_record::InvalidKey;
        // Bit zero is the starter cruiser and is considered acknowledged.
        // Later bits are queued exactly when their career threshold is
        // crossed and survive until the native OK dialog is constructed.
        std::uint16_t nPendingFleetNotificationMask = 0u;
        std::uint16_t nShownFleetNotificationMask = kStarterFleetNotificationMask;
        std::array<SPhoneMessage, kPromotionMessageCount> promotionMessages{};
        std::array<SVehicleArrests, kVehicleArrestRecordCount> vehicleArrests{};
    };

    bool Install(TLog pLog);

    void AddListener(IPoliceCareerListener* listener)
    {
        m_listeners.AddListener(listener);
    }

    void RemoveListener(IPoliceCareerListener* listener)
    {
        m_listeners.RemoveListener(listener);
    }

    bool IsInstalled() const
    {
        return m_bInstalled;
    }

    bool HasActivePoliceProfile() const;
    SState GetState() const;
    bool RefreshFromActiveUserProfile();
    // Shared native profile path, independent of whether the Police branch exists.
    bool ResolveActiveNativePath(char* path, std::size_t capacity);

    // Continue/Autopark initialize the Police branch beside the current save
    // when needed; neither action invokes the stock racer CStartNewCareer path
    // or replaces the native profile.
    bool EnsureActivePoliceProfile();

    void SynchronizeSelectedCars(std::uint32_t nSelectedRacerCar, std::uint32_t nSelectedServiceCar);
    // Native race parameters may be reused; interval identifies this race run.
    PoliceCampaignResult RecordRaceResult(
        std::uint32_t expectedProfile,
        std::uint64_t raceInterval,
        bool bVictory,
        std::uint8_t nArrests,
        std::uint8_t nEscapedSuspects,
        std::uint32_t nCashReward,
        std::uint8_t nBlacklistOpponentBin = 0u,
        bool bBossSeriesCompleted = false);
    bool GetPendingFleetNotification(std::size_t& nFleetIndex) const;
    bool MarkFleetNotificationShown(std::size_t nFleetIndex);
    bool FlushActive();
    bool RememberFleetModels(const std::vector<SKnownFleetModel>& models);
    std::uint32_t GetVehicleArrests(std::uint32_t key) const;
    std::uint32_t RecordVehicleArrest(std::uint32_t key, float heat);
    void ClearVehicleArrests(std::uint32_t key);
    // Frontend-thread only; the native phone updates read/deleted flags in
    // place, exactly as for native SMSDatum records. Pointer remains stable.
    SPhoneMessage* GetPromotionMessage(std::size_t index);
    std::uint32_t GetActiveIdentity() const;
    bool TrackMilestone(std::uint8_t index);
    std::uint8_t RecordMilestoneArrest(std::uint32_t identity, std::uint8_t bin, const PoliceMilestoneArrest& arrest);

    // Public for deterministic core tests and executable-profile validation.
    static bool IsNativeProfilePath(const char* szPath);
    static bool BuildSidecarPath(const char* szNativePath, char* szSidecarPath, std::size_t nSidecarPathSize);

private:
    friend class PoliceProfileStorage;
    std::uint64_t m_lastRecordedRaceInterval = 0;

    struct SaveSnapshot
    {
        char nativePath[MAX_PATH]{};
        SState state{};
    };

    bool CaptureSaveSnapshot(SaveSnapshot& snapshot) const;
    void PersistAndNotifyProgress(PoliceCareerProgressEvent progress, const char* failureMessage);
    Listeners<IPoliceCareerListener> m_listeners;
    PoliceCareerProgressEvent CaptureProgressLocked(std::uint8_t completedMilestones = 0) const;
    void NotifyProgress(const PoliceCareerProgressEvent& event);
    // Acquire before m_lock: serialize snapshots, file publication and activation.
    CriticalSection m_saveLock;
    using TCreateFileA = HANDLE(WINAPI*)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
    using TCloseHandle = BOOL(WINAPI*)(HANDLE);

    using STrackedFile = NativeProfileFiles::STrackedFile;

    struct SNativeFingerprint final
    {
        std::uint64_t nIdentity = 0u;
        std::uint32_t nFileSize = 0u;
    };

    static HANDLE WINAPI HookCreateFileA(
        LPCSTR szFileName,
        DWORD nDesiredAccess,
        DWORD nShareMode,
        LPSECURITY_ATTRIBUTES pSecurity,
        DWORD nCreationDisposition,
        DWORD nFlags,
        HANDLE hTemplateFile
    );
    static BOOL WINAPI HookCloseHandle(HANDLE hObject);

    HANDLE OnCreateFileA(
        LPCSTR szFileName,
        DWORD nDesiredAccess,
        DWORD nShareMode,
        LPSECURITY_ATTRIBUTES pSecurity,
        DWORD nCreationDisposition,
        DWORD nFlags,
        HANDLE hTemplateFile
    );
    BOOL OnCloseHandle(HANDLE hObject);
    void ObserveClosedNativeFile(const STrackedFile& tracked, bool bCloseSucceeded);
    bool ActivateNativeProfile(const char* szNativePath);
    bool CreatePoliceProfile(const char* szNativePath);
    static std::uint32_t CalculateStateChecksum(const void* pData, std::size_t nSize);
    void NFSLog(const char* szMessage) const;
    void AwardExperienceLocked(std::uint32_t reward, std::uint8_t caseBin = 0u);

    static CPoliceCareerProfile* s_pInstance;

    mutable CRITICAL_SECTION m_lock{};
    NativeProfileFiles m_profileFiles{m_lock};
    TCreateFileA m_pCreateFileA = nullptr;
    TCloseHandle m_pCloseHandle = nullptr;
    TLog m_pLog = nullptr;
    SState m_state{};
    char m_szActiveNativePath[MAX_PATH]{};
    bool m_bInstalled = false;
    bool m_bActivePoliceProfile = false;
};
} // namespace cpa::career
