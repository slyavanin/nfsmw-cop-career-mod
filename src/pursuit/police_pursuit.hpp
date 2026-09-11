#pragma once

#include <windows.h>

#include "audio/police_pursuit_music.hpp"
#include "pursuit/police_bullhorn_controller.hpp"
#include "pursuit/police_player_session.hpp"
#include "pursuit/police_pursuit_request_target.hpp"
#include "pursuit/police_radio_controller.hpp"
#include "pursuit/police_suspect_observation_controller.hpp"
#include "pursuit/police_target_selector.hpp"
#include "pursuit/types/pursuit_target.hpp"

namespace cpa
{

struct SPolicePursuitDetection
{
    void* m_pSpeedingCandidate = nullptr;
    std::uint32_t m_nCandidateWorldGeneration = 0;
    DWORD m_dwCandidateSince = 0;
    DWORD m_dwCandidateLastSeen = 0;
    void* m_pAcceptedOffender = nullptr;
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
    void* m_pRadioPromotedPursuit = nullptr;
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

    void Reset();
    void ResetNativeRegistration();
    void ResetTargets();

    PolicePlayerPursuitSession& GetSession();
    PolicePursuitRequestTarget& GetRequestTarget();
    PoliceRadioController& GetRadio();
    PoliceBullhornController& GetBullhorn();
    CPoliceSuspectObservationController&
    GetSuspectObservations();
    CPolicePursuitMusic& GetMusic();
    PoliceTargetSelector& GetTargetSelector();

    PursuitTarget* GetTargets();
    int GetTargetCount() const;
    int& TargetCount();
    PursuitTarget* FindTarget(void* pSimable);

    void*& FocusTarget();
    void*& PlayerTarget();
    void*& NativePursuit();
    void*& RegisteredVehicle();
    void*& LastRegisteredTask();
    void* volatile& PendingVehicle();
    void*& RequestInFlightVehicle();

    DWORD& NextRetargetTime();
    bool& NativeJoinFailed();
    DWORD& JoinFailureUntil();
    SPolicePursuitDetection& GetDetection();
    SPolicePursuitDiagnostics& GetDiagnostics();
    SPolicePursuitArrest& GetArrest();

private:
    PolicePlayerPursuitSession m_session;
    PolicePursuitRequestTarget m_requestTarget;
    PoliceRadioController m_radio;
    PoliceBullhornController m_bullhorn;
    CPoliceSuspectObservationController
        m_suspectObservations;
    CPolicePursuitMusic m_music;
    PoliceTargetSelector m_targetSelector;
    PursuitTarget m_targets[MAX_TARGETS]{};
    int m_nTargetCount = 0;
    void* m_pFocusTarget = nullptr;
    void* m_pPlayerTarget = nullptr;
    void* m_pNativePursuit = nullptr;
    void* m_pRegisteredVehicle = nullptr;
    void* m_pLastRegisteredTask = nullptr;
    void* volatile m_pPendingVehicle = nullptr;
    void* m_pRequestInFlightVehicle = nullptr;
    DWORD m_dwNextRetargetTime = 0;
    bool m_bNativeJoinFailed = false;
    DWORD m_dwJoinFailureUntil = 0;
    SPolicePursuitDetection m_detection;
    SPolicePursuitDiagnostics m_diagnostics;
    SPolicePursuitArrest m_arrest;
};

} // namespace cpa
