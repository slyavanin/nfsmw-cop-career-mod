#pragma once

#include <cstdint>

namespace cpa
{

enum class EPolicePlayerLifecyclePhase : std::uint8_t
{
    Detached,
    Binding,
    Patrol,
    Pursuit,
    Suspended
};

struct SPolicePlayerFrameContext
{
    void* m_pSimable = nullptr;
    void* m_pVehicle = nullptr;
    bool m_bPoliceVehicle = false;
    bool m_bDrivingSessionActive = false;
    bool m_bLoading = false;
    bool m_bFreeroam = false;
    bool m_bRaceActive = false;
};

struct SPolicePlayerCoreCapabilities
{
    bool m_bFindInterface = false;
    bool m_bCopManagerUpdate = false;
    bool m_bCopManagerAddVehicle = false;
    bool m_bHudTick = false;

    bool IsReady() const;
};

// Authoritative lifetime of the virtual police unit represented by PlayerCar.
// Native PlayerCar ownership remains with LocalPlayer; this object only tracks
// when sidecar police interfaces may be exposed and which world generation
// owns their non-owning pointers.
class CPolicePlayerLifecycle final
{
public:
    void SetCoreCapabilities(
        const SPolicePlayerCoreCapabilities& capabilities);
    bool IsCoreReady() const;
    bool ShouldRun(
        const SPolicePlayerFrameContext& frame) const;

    bool BeginBinding(void* pSimable, void* pVehicle);
    void EnterPatrol();
    void EnterPursuit();
    void Suspend();
    void Detach();

    bool HoldsPoliceRole() const;
    bool IsRuntimeActive() const;
    bool WasRaceActive() const;
    void SetRaceActive(bool bActive);
    bool IsBoundTo(void* pSimable, void* pVehicle) const;

    EPolicePlayerLifecyclePhase GetPhase() const;
    std::uint32_t GetWorldGeneration() const;

private:
    void AdvanceGeneration();

    SPolicePlayerCoreCapabilities m_capabilities;
    EPolicePlayerLifecyclePhase m_phase =
        EPolicePlayerLifecyclePhase::Detached;
    void* m_pSimable = nullptr;
    void* m_pVehicle = nullptr;
    std::uint32_t m_nWorldGeneration = 0;
    bool m_bRaceActive = false;
};

} // namespace cpa
