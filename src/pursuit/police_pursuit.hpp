#pragma once

#include "platform/atomic_pointer.hpp"

#include "platform/sdk.hpp"

#include <windows.h>

#include <NFSMODSDK/Game.MW05/AI/AITarget.h>
#include "pursuit/police_target_selector.hpp"
#include "pursuit/pursuit_target.hpp"
#include "pursuit/pursuit_session.hpp"
#include "pursuit/police_pursuit_continuation.hpp"

namespace cpa::runtime
{
class CPursuitSystem;
}

namespace cpa
{
struct SPolicePursuitDiagnostics
{
    bool m_bBrokerRearmed = false;
    bool m_bBrokerDeferred = false;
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
    CPolicePursuit();

    // Reset only this pursuit data. CPursuitSystem also resets player/audio services.
    void Reset();
    void ResetNativeRegistration();

    nfs::CAITarget& GetRequestTarget();
    PoliceTargetSelector& GetTargetSelector();

    native::AITarget*& GetPlayerTarget();
    native::IPursuit* GetNativePursuit() const;
    native::IVehicle* GetRegisteredVehicle() const;
    native::IPursuit*& GetLastRegisteredTask();
    AtomicPointer<native::IVehicle>& GetPendingVehicle();
    native::IVehicle*& RequestInFlightVehicle();

    bool& HasNativeJoinFailed();
    DWORD& GetJoinFailureUntil();
    SPolicePursuitDiagnostics& GetDiagnostics();
    SPolicePursuitArrest& GetArrest();

    const PoliceTargetSelector& GetTargetSelector() const
    {
        return m_targetSelector;
    }

    DWORD GetJoinFailureUntil() const
    {
        return m_dwJoinFailureUntil;
    }

    bool HasNativeJoinFailed() const
    {
        return m_bNativeJoinFailed;
    }

private:
    friend class runtime::CPursuitSystem;
    void SetRegistration(native::IPursuit* pursuit, native::IVehicle* vehicle);
    PursuitSession m_session;
    CPolicePursuitContinuation m_continuation;
    nfs::CAITarget m_requestTarget;
    PoliceTargetSelector m_targetSelector;
    native::AITarget* m_pPlayerTarget = nullptr;
    native::IPursuit* m_pNativePursuit = nullptr;
    native::IVehicle* m_pRegisteredVehicle = nullptr;
    native::IPursuit* m_pLastRegisteredTask = nullptr;
    AtomicPointer<native::IVehicle> m_pPendingVehicle;
    native::IVehicle* m_pRequestInFlightVehicle = nullptr;
    bool m_bNativeJoinFailed = false;
    DWORD m_dwJoinFailureUntil = 0;
    SPolicePursuitDiagnostics m_diagnostics;
    SPolicePursuitArrest m_arrest;
};
} // namespace cpa
