#pragma once

#include "platform/mw05/types.hpp"
#include "pursuit/pursuit_ai.hpp"
#include "ai/ai_state.hpp"

#include <cstdint>

#include "pursuit/pursuit.hpp"
#include "core/vector3.hpp"

namespace cpa::nfs
{
class IVehicleView;
class ISimableView;

// MW05 performance ratings used by native opponent matching (0..1).
struct VehiclePerformance
{
    float topSpeed = 0.0f;
    float handling = 0.0f;
    float acceleration = 0.0f;
};

// Borrowed MW05::ISimable interface, not the primary Simable object.
class ISimableView final
{
public:
    using NativeType = NFSPluginSDK::MW05::ISimable;
    ISimableView() = default;
    explicit ISimableView(NativeType* pNativeSimable);

    static ISimableView GetPlayer();

    bool IsValid() const;
    NativeType* GetNativeObject() const;
    IVehicleView GetVehicle() const;
    std::uint32_t GetHandle() const;
    bool RequestDespawn() const;

private:
    NativeType* m_pNativeSimable = nullptr;
};

// Borrowed MW05::IVehicleAI returned by IVehicle::GetAIVehiclePtr.
class IVehicleAIView final
{
public:
    using NativeType = NFSPluginSDK::MW05::IVehicleAI;
    IVehicleAIView() = default;
    explicit IVehicleAIView(native::IVehicleAI* pNativeAI);

    bool IsValid() const;
    NativeType* GetNativeObject() const;
    bool IsPoliceUnit() const;
    bool IsPoliceCar() const;
    bool HasGoal(AIGoal goal) const;
    bool HasAction(AIAction action) const;
    // Main simulation thread only. False leaves an empty snapshot; individual
    // availability flags distinguish partially readable native state.
    bool ReadState(AIState& state) const;
    bool StartPatrol() const;
    bool EnableSimplePhysics() const;
    bool DisableSimplePhysics() const;
    IPursuitAIView GetPursuitAI() const;
    IPursuitView GetPursuit() const;
    // Local field operations; these do not detach native pursuit participants.
    bool ClearPursuitLink(bool& changed) const;
    void ClearPursuitLinkIf(native::IPursuit* expected) const;
    CAITarget GetTarget() const;
    IVehicleView GetVehicle() const;

private:
    NativeType* m_pNativeAI = nullptr;
};

// Non-owning native IVehicle view. It is safe to copy and never changes game
// ownership. Vehicle-specific virtual calls are named at this boundary.
class IVehicleView final
{
public:
    using NativeType = NFSPluginSDK::MW05::IVehicle;
    IVehicleView() = default;
    explicit IVehicleView(NativeType* pNativeVehicle);

    static IVehicleView Find(const ISimableView& simable);

    bool IsValid() const;
    NativeType* GetNativeObject() const;
    ISimableView GetSimable() const;
    const Vector3* GetPosition() const;
    float GetAbsoluteSpeed() const;
    bool GetPerformance(VehiclePerformance& performance) const;
    bool ComputeHeading(Vector3& heading) const;
    const char* GetVehicleName() const;
    const char* GetDisplayName() const;
    static bool IsPoliceName(const char* name);
    bool ComputeHeading(Vector3* heading) const;
    bool IsPoliceVehicle() const;
    bool IsDestroyed() const;
    bool IsActive() const;
    bool IsRacer() const;
    bool IsStoppedOrUnavailable() const;
    IVehicleAIView GetAIVehiclePtr() const;
    native::IPerpetrator* GetPerpetrator() const;
    void* FindInterface(std::uintptr_t nHandleFunction) const;
    bool SetGlare(std::uint32_t nLight, bool bEnabled) const;
    bool SetPoliceLightChannels(std::uint32_t nChannels, bool bEnabled) const;
    void SetPoliceLights(bool bEnabled) const;
    bool ForceStopOn() const;
    bool ForceStopOn(std::uint32_t nStopType) const;

private:
    NativeType* m_pNativeVehicle = nullptr;
};
} // namespace cpa::nfs
