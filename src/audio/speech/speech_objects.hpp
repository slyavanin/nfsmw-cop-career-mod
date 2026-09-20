#pragma once
#include "platform/mw05/types.hpp"
#include "core/vector3.hpp"
#include <cstddef>
#include <cstdint>
namespace cpa::nfs
{
// Borrowed Speech::SoundAI primary and its secondary Sim::IActivity.
class SoundAIView final
{
public:
    explicit SoundAIView(
    void* object = nullptr) :
        m_object(object)
    {
    }
    static SoundAIView FromActivity(native::IActivity* activity);
    static bool IsSupportedActivity(native::IActivity* activity);
    bool IsValid() const;
    void* GetNativeObject() const
    {
        return IsValid() ? m_object : nullptr;
    }
    native::IActivity* GetActivity() const;
    // Field access requires IsValid() in the current native callback.
    void* GetDispatcher() const;
    void* GetLeader() const;
    void* GetLatestCop() const;
    native::IPursuit* GetPursuit() const;
    void* GetAiPursuit() const;
    void* GetStrategyFlow() const;
    void* GetRoadblockFlow() const;
    void* GetSetupFlow() const;
    std::uint32_t GetFlags() const;
    int GetFocus() const;
    int GetPursuitState() const;
    void SetPursuit(native::IPursuit* pursuit) const;
    void SetPursuitState(int state) const;
    void SetFocus(int focus) const;
    void SetFlags(std::uint32_t flags) const;
    bool DescribeVehiclePaint(native::IVehicle* vehicle) const;
    void SetHeat(int heat) const;
    void SetSpeedMph(float speed) const;
    void SetPosition(const Vector3& position) const;
    void SetHeading(const Vector3& heading) const;
    void SetDirection(int direction) const;
    void SetStreet(int street) const;
    int GetDirection() const;
    int GetStreet() const;
    void* GetPaintDescription() const;
    void* GetModelAttributes() const;


private:
    void* m_object;
};
class EAXCopView final
{
public:
    explicit EAXCopView(
    void* object) :
        m_object(object)
    {
    }
    bool IsValid() const;
    std::uintptr_t GetMethodAddress(std::size_t slot) const;
    bool SetupBullhorn() const;
    // Requires a validated actor and AttemptVehicleStop entrypoint.
    void AttemptVehicleStop() const;
    int GetState() const;
    void SetState(int state) const;
    void SetObservation(float distance, bool hasSight) const;
    bool HasSight() const;
    void SetSight(bool visible) const;
    void SetActive(bool active) const;

private:
    void* m_object;
};
} // namespace cpa::nfs
