#pragma once

#include <cstdint>

#include "nfs/pursuit.hpp"
#include "pursuit/player_pursuit_ai.hpp"

namespace cpa::nfs {

class CIVehicle;
class CSimable;

// A reversible, per-player lease on the native traffic barrier exclusion bit.
// Call on the gameplay thread; pass the current player, never a saved Simable.
class CPlayerBarrierFilter final {
public:
    static bool IsSupported();
    // Apply also checks the executable profile; callers need not call IsSupported.
    bool Apply(const CSimable& currentPlayer);
    void Restore(const CSimable& currentPlayer);
    bool IsAppliedTo(const CSimable& currentPlayer) const;

private:
    void* m_player = nullptr;
    void* m_body = nullptr;
    void* m_collider = nullptr;
    std::uint32_t m_bodyBit = 0;
    std::uint32_t m_colliderBit = 0;
};

class CSimable final {
public:
    CSimable() = default;
    explicit CSimable(void* pNativeSimable);

    bool IsValid() const;
    void* GetNativeObject() const;
    CIVehicle GetVehicle() const;
    bool RequestDespawn() const;

private:
    void* m_pNativeSimable = nullptr;
};

// Installs only camera callsite adapters, leaving other world queries untouched.
// The callback is evaluated on the gameplay thread and must remain valid.
class CCameraBarrierFilter final {
public:
    static bool Install(bool (*enabled)());
};

class CAIVehicle final {
public:
    CAIVehicle() = default;
    explicit CAIVehicle(void* pNativeAI);

    bool IsValid() const;
    void* GetNativeObject() const;
    bool IsPoliceUnit() const;
    CAIPursuit GetPursuit() const;
    CAITarget GetPersonalTarget() const;
    CIVehicle GetVehicle() const;

private:
    void* m_pNativeAI = nullptr;
};

// Non-owning native IVehicle view. It is safe to copy and never changes game
// ownership. Vehicle-specific virtual calls are named at this boundary.
class CIVehicle final {
public:
    CIVehicle() = default;
    explicit CIVehicle(void* pNativeVehicle);

    static CIVehicle Find(const CSimable& simable);

    bool IsValid() const;
    void* GetNativeObject() const;
    CSimable GetSimable() const;
    const Vector3* GetPosition() const;
    float GetAbsoluteSpeed() const;
    bool GetHeading(Vector3& heading) const;
    bool HasDirectViewOf(const CIVehicle& target) const;
    const char* GetName() const;
    bool IsPoliceVehicle() const;
    bool IsDestroyed() const;
    bool IsActive() const;
    CAIVehicle GetAI() const;
    void* FindInterface(std::uintptr_t nHandleFunction) const;
    bool SetGlare(
        std::uint32_t nLight, bool bEnabled) const;
    bool SetPoliceLightChannels(
        std::uint32_t nChannels, bool bEnabled) const;
    void SetPoliceLights(bool bEnabled) const;
    bool ForceStopOn() const;
    bool ForceStopOn(std::uint32_t nStopType) const;
    bool CommitRacerBust() const;

private:
    void* m_pNativeVehicle = nullptr;
};

// Compatibility shim for legacy call sites. New subsystems should accept
// CSimable/CIVehicle/CAIVehicle instead of unrelated void pointers.
class VehicleFacade final {
public:
    static void* Find(void* simable);
    static void* FindInterface(
        void* vehicle, std::uintptr_t handleFunction);
    static const Vector3* Position(void* vehicle);
    static float AbsoluteSpeed(void* vehicle);
    static bool Heading(void* vehicle, Vector3* heading);
    static bool SetGlare(
        void* vehicle, std::uint32_t light, bool enabled);
    static bool SetPoliceLightChannels(
        void* vehicle, std::uint32_t channels, bool enabled);
    static void SetPoliceLights(void* vehicle, bool enabled);
    static const char* Name(void* vehicle);
    // Borrowed string in the current game's language encoding.
    static const char* DisplayName(void* vehicle);
    static bool IsDestroyed(void* vehicle);
    static bool IsActive(void* vehicle);
    static void* Ai(void* vehicle);
    static void* AiPursuit(void* ai);
    static void* AiPersonalTarget(void* ai);
    static void* AiVehicle(void* ai);
    static bool IsPoliceAi(void* ai);
    static bool IsPoliceName(const char* szVehicleName);
    static bool ForceStopOn(void* vehicle);
    static bool ForceStopOn(
        void* vehicle, std::uint32_t stopType);
    static bool CommitRacerBust(void* vehicle);
};

}  // namespace cpa::nfs
