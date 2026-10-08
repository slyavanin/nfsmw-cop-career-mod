#pragma once

#include "platform/mw05/types.hpp"

namespace cpa::nfs
{
// Non-owning view over the global AICopManager. It deliberately exposes the
// stock police roster as read-only: PlayerCar is registered with pursuit and
// SoundAI separately and must never be transferred to AI vehicle ownership.
class CAICopManager final
{
public:
    // Snapshot of this manager's roster; it borrows the current world storage.
    class PoliceVehicleRoster final
    {
    public:
        PoliceVehicleRoster() = default;
        PoliceVehicleRoster(native::IVehicle** pVehicles, int nCapacity, int nCount);

        bool IsValid() const;
        native::IVehicle** GetData() const;
        int GetCapacity() const;
        int GetCount() const;
        native::IVehicle* GetVehicle(int nIndex) const;
        bool Contains(native::IVehicle* pVehicle) const;

    private:
        native::IVehicle** m_pVehicles = nullptr;
        int m_nCapacity = -1;
        int m_nCount = -1;
        bool m_bValid = false;
    };

    CAICopManager() = default;
    explicit CAICopManager(native::AICopManager* pNativeManager);

    static CAICopManager Get();

    bool IsValid() const;
    native::AICopManager* GetNativeObject() const;
    bool AllowsNewPursuits() const;
    bool IsVehicleSpawningEnabled() const;
    int GetActivePoliceCount() const;
    int GetMaximumPoliceCount() const;
    bool SetMaximumPoliceCount(int nMaximum) const;
    int GetSupportRequestCount() const;
    native::IPursuit* GetSupportRequestPursuit() const;
    bool ClearSupportRequestIf(native::IPursuit* pPursuit) const;
    native::IVehicle* GetPursuitRequestVehicle() const;
    bool SetPursuitRequestVehicle(native::IVehicle* pVehicle) const;
    bool ClearPursuitRequestVehicleIf(native::IVehicle* pVehicle) const;
    PoliceVehicleRoster GetPoliceVehicleRoster() const;
    native::IActivity* GetSpeechActivity() const;

private:
    native::AICopManager* m_pNativeManager = nullptr;
};
} // namespace cpa::nfs
