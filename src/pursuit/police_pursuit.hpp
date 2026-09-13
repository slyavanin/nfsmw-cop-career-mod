#pragma once

#include "core/atomic_pointer.hpp"

#include "nfs/mw05/types.hpp"

#include <windows.h>

#include "nfs/ai_target.hpp"
#include "pursuit/police_suspect_observation_controller.hpp"
#include "pursuit/police_target_selector.hpp"
#include "pursuit/types/pursuit_target.hpp"

namespace cpa
{
struct SPolicePursuitDetection
{
    native::ISimable* m_pSpeedingCandidate = nullptr;
    std::uint32_t m_nCandidateWorldGeneration = 0;
    DWORD m_dwCandidateSince = 0;
    DWORD m_dwCandidateLastSeen = 0;
    native::ISimable* m_pAcceptedOffender = nullptr;
    std::uint32_t m_nAcceptedWorldGeneration = 0;
    bool m_bPursuitKeyWasDown = false;
    DWORD m_dwNextRequest = 0;
};

struct SPolicePursuitDiagnostics
{
    bool m_bBrokerRearmed = false;
    bool m_bBrokerDeferred = false;
    int m_nLastCopCount = -1;
    int m_nLastTargetCount = -1;
    native::IPursuit* m_pRadioPromotedPursuit = nullptr;
    void* m_pRadioPromotionFailure = nullptr;
    void* m_pBullhornFailure = nullptr;
};

struct SPolicePursuitArrest
{
    void* m_pTarget = nullptr;
    std::uint32_t m_nTargetWorldGeneration = 0;
    DWORD m_dwNextStopGoal = 0;
    bool m_bStopGoalAssigned = false;
};

// Police-side pursuit ownership for PlayerCar. This class deliberately keeps
// the offender-side AIVehicleHuman::mPursuit link out of its state.
class CPolicePursuit final
{
public:
    static constexpr int MAX_TARGETS = 16;

    CPolicePursuit();

    // Reset only this pursuit data. CPursuitSystem also resets player/audio services.
    void Reset();
    void ResetNativeRegistration();
    void ResetTargets();
    void ReplaceTargets(const PursuitTarget* targets, int count);

    nfs::CAITarget& GetRequestTarget();
    CPoliceSuspectObservationController& GetSuspectObservations();
    PoliceTargetSelector& GetTargetSelector();

    PursuitTarget* GetTargets();
    int GetTargetCount() const;
    int& TargetCount();
    PursuitTarget* FindTarget(native::ISimable* pSimable);

    native::ISimable*& FocusTarget();
    native::AITarget*& PlayerTarget();
    native::IPursuit*& NativePursuit();
    native::IVehicle*& RegisteredVehicle();
    native::IPursuit*& LastRegisteredTask();
    AtomicPointer<native::IVehicle>& PendingVehicle();
    native::IVehicle*& RequestInFlightVehicle();

    DWORD& NextRetargetTime();
    bool& NativeJoinFailed();
    DWORD& JoinFailureUntil();
    SPolicePursuitDetection& GetDetection();
    SPolicePursuitDiagnostics& GetDiagnostics();
    SPolicePursuitArrest& GetArrest();

private:
    nfs::CAITarget m_requestTarget;
    CPoliceSuspectObservationController m_suspectObservations;
    PoliceTargetSelector m_targetSelector;
    PursuitTarget m_targets[MAX_TARGETS]{};
    int m_nTargetCount = 0;
    native::ISimable* m_pFocusTarget = nullptr;
    native::AITarget* m_pPlayerTarget = nullptr;
    native::IPursuit* m_pNativePursuit = nullptr;
    native::IVehicle* m_pRegisteredVehicle = nullptr;
    native::IPursuit* m_pLastRegisteredTask = nullptr;
    AtomicPointer<native::IVehicle> m_pPendingVehicle;
    native::IVehicle* m_pRequestInFlightVehicle = nullptr;
    DWORD m_dwNextRetargetTime = 0;
    bool m_bNativeJoinFailed = false;
    DWORD m_dwJoinFailureUntil = 0;
    SPolicePursuitDetection m_detection;
    SPolicePursuitDiagnostics m_diagnostics;
    SPolicePursuitArrest m_arrest;
};
} // namespace cpa
