#pragma once
#include "platform/mw05/types.hpp"
#include "audio/speech/sound_ai_enums.hpp"
#include "core/vector3.hpp"
#include <cstddef>
#include <cstdint>

namespace cpa::nfs
{
struct PoliceSpeechSpec;
class EAXCopView;

// Native SoundAI-owned record, released by its existing cleanup path.
struct VehiclePaintDescription final
{
    std::uint32_t color;
    std::uint32_t flags;
};

static_assert(sizeof(VehiclePaintDescription) == 8);

// Borrowed Speech::SoundAI primary and its secondary Sim::IActivity.
class SoundAIView final
{
public:
    struct VoiceActorPair
    {
        std::uint32_t unitId;
        native::EAXCop* actor;
    };

    bool ReadVoiceActors(VoiceActorPair** begin, VoiceActorPair** end) const;

    explicit SoundAIView(native::SoundAI* object = nullptr) :
        m_object(object)
    {
    }

    static SoundAIView CreateFromActivity(native::IActivity* activity);
    static bool IsSupportedActivity(native::IActivity* activity);
    bool IsValid() const;

    native::SoundAI* GetNativeObject() const
    {
        return IsValid() ? m_object : nullptr;
    }

    native::IActivity* GetActivity() const;
    // Caller validates all entrypoints before starting a registration transaction.
    void AddCop(native::IVehicle* vehicle) const;
    void RemoveCop(std::uint32_t actorId) const;
    bool MakeLeader(native::EAXCop* actor) const;
    bool ExchangeFreeVoice(EAXCopView actor, int wantedId) const;
    // Field access requires IsValid() in the current native callback.
    native::SpeechDispatcher* GetDispatcher() const;
    native::EAXCop* GetLeader() const;
    native::EAXCop* GetLatestCop() const;
    native::IPursuit* GetPursuit() const;
    native::IPursuit* GetAiPursuit() const;
    native::StrategyFlow* GetStrategyFlow() const;
    native::RoadblockFlow* GetRoadblockFlow() const;
    native::SetupFlow* GetSetupFlow() const;
    std::uint32_t GetFlags() const;
    int GetFocus() const;
    int GetPursuitState() const;
    float GetNearestCopDistance() const;
    int GetCopObservationCount() const;
    float GetSpeedMph() const;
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
    VehiclePaintDescription* GetPaintDescription() const;
    void* GetModelAttributes() const;

private:
    native::SoundAI* m_object;
};

class EAXCopView final
{
public:
    explicit EAXCopView(native::EAXCop* object) :
        m_object(object)
    {
    }

    bool IsValid() const;
    std::uintptr_t GetMethodAddress(std::size_t slot) const;
    bool SetupBullhorn() const;
    bool SupportsReport(const PoliceSpeechSpec& report) const;
    bool Report(const PoliceSpeechSpec& report, std::uint32_t argument, std::uint32_t secondArgument) const;
    bool ReportSpikeStripDeployment() const;
    bool ReportLocation() const;
    bool ReportManeuver(EPoliceSuspectManeuver maneuver) const;
    bool RegainVisual() const;
    bool CanReportArrest() const;
    void ReportArrest() const; // Requires CanReportArrest() before mutating actor state.
    bool ExecuteStrategy() const;
    bool AnnounceStrategy(int formation) const;
    // Requires a validated actor and AttemptVehicleStop entrypoint.
    void AttemptVehicleStop() const;
    int GetVoiceId() const;
    void SetVoiceId(int voiceId) const;
    void SetObservation(float distance, bool hasSight) const;
    bool HasSight() const;
    void SetSight(bool visible) const;
    void SetActive(bool active) const;

private:
    native::EAXCop* m_object;
};
} // namespace cpa::nfs
