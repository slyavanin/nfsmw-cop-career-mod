#pragma once

namespace cpa::nfs
{

class CPoliceVehicleRoster final
{
public:
    CPoliceVehicleRoster() = default;
    CPoliceVehicleRoster(
        void** pVehicles, int nCapacity, int nCount);

    bool IsValid() const;
    void** GetData() const;
    int GetCapacity() const;
    int GetCount() const;
    void* GetVehicle(int nIndex) const;
    bool Contains(void* pVehicle) const;

private:
    void** m_pVehicles = nullptr;
    int m_nCapacity = -1;
    int m_nCount = -1;
    bool m_bValid = false;
};

// Non-owning view over the global AICopManager. It deliberately exposes the
// stock police roster as read-only: PlayerCar is registered with pursuit and
// SoundAI separately and must never be transferred to AI vehicle ownership.
class CAICopManager final
{
public:
    CAICopManager() = default;
    explicit CAICopManager(void* pNativeManager);

    static CAICopManager Get();

    bool IsValid() const;
    void* GetNativeObject() const;
    bool AllowsNewPursuits() const;
    int GetActivePoliceCount() const;
    int GetMaximumPoliceCount() const;
    bool SetMaximumPoliceCount(int nMaximum) const;
    int GetSupportRequestCount() const;
    void* GetSupportRequestPursuit() const;
    bool ClearSupportRequestIf(void* pPursuit) const;
    void* GetPursuitRequestVehicle() const;
    bool SetPursuitRequestVehicle(void* pVehicle) const;
    bool ClearPursuitRequestVehicleIf(void* pVehicle) const;
    CPoliceVehicleRoster GetPoliceVehicleRoster() const;
    void* GetSpeechActivity() const;

private:
    void* m_pNativeManager = nullptr;
};

} // namespace cpa::nfs
