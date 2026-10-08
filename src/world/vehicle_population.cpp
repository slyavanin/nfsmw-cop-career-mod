#include "world/vehicle_population.hpp"
#include "world/vehicle_list.hpp"
#include "race/opponent_generator.hpp"
#include "race/racer_factory.hpp"
#include "world/road_navigation.hpp"
#include "race/racer_vehicle.hpp"
#include "race/race_vehicle_cache.hpp"
#include "game/game_random.hpp"
#include "game/game.hpp"

#include <cstddef>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "platform/logger.hpp"
#include "race/race_status.hpp"

namespace cpa
{
using namespace nfs;

namespace
{
constexpr unsigned kPerformanceBandCount = 4;
constexpr float kHeadingLengthEpsilon = 0.001f;
constexpr float kMinimumForwardProjection = 0.3f;
constexpr float kSpawnLeadSeconds = 3.0f;
constexpr float kDefaultSpawnLeadMeters = 140.0f;
constexpr float kMinimumSpawnLeadMeters = 110.0f;
constexpr float kMaximumSpawnLeadMeters = 240.0f;
constexpr float kSpawnSearchRadiusFactor = 1.6f;
constexpr float kBasePerformanceRating = 0.15f;
constexpr float kPerformanceRatingStep = 0.25f;

constexpr float kSpawnDistanceFactors[] = {1.0f, 1.25f, 0.8f, 1.5f};
constexpr std::uint32_t kSpawnRetryMs = 2000;
constexpr float kMinimumSpawnDistanceMeters = 80.0f;
constexpr float kSpawnSpeedMetersPerSecond = 25.0f;
constexpr float kDespawnDistanceMeters = 1000.0f;
constexpr float kSpawnClearanceMeters = 15.0f;
constexpr std::uint32_t kUpdateDeadlineToleranceMs = 1000;
constexpr std::uint32_t kUpdateIntervalMs = 250;
constexpr std::uint32_t kDistantDespawnDelayMs = 60000;
} // namespace

namespace
{
constexpr std::uint32_t kSpawnInterval = 30000;
VehiclePopulation* Population = nullptr;

bool RetainPopulationVehicle(const IVehicleView& vehicle)
{
    return Population && g_pGame->pRace->GetStatus().IsFreeroam() && g_pGame->pWorld->IsAvailable() && Population->
           KeepsVehicle(vehicle);
}

bool IsSupported()
{
    if (!GameRandom::IsAvailable() || !RoadNavigation::IsAvailable() || !RacerVehicle::IsAvailable() || !
        RaceVehicleCache::InstallRetentionPolicy(&RetainPopulationVehicle))
    {
        Logger::Write("freeroam racers disabled: native population API unavailable", true);
        return false;
    }
    return true;
}

bool IsNoticeablePosition(const IVehicleView& player, const Vector3& position, float maximumDistance)
{
    const auto* origin = player.GetPosition();
    Vector3 forward{};
    if (!origin || !std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z) || !player.
        ComputeHeading(forward))
    {
        return false;
    }
    const float dx = position.x - origin->x, dz = position.z - origin->z;
    const float distance = std::sqrt(dx * dx + dz * dz);
    const float length = std::sqrt(forward.x * forward.x + forward.z * forward.z);
    return std::isfinite(distance) && distance >= kMinimumSpawnDistanceMeters && distance <= maximumDistance && length >
           kHeadingLengthEpsilon && (dx * forward.x + dz * forward.z) >= kMinimumForwardProjection * distance * length;
}

enum class SpawnPurpose
{
    Ambient, Assignment
};

bool IsAssignmentPosition(const Vector3& origin, const Vector3& position, float lead)
{
    return std::isfinite(position.x) && std::isfinite(position.y) && std::isfinite(position.z) &&
           CalculateDistanceSquared(origin, position) >= kSpawnClearanceMeters * kSpawnClearanceMeters && CalculateDistanceSquared(
               origin,
               position
           ) <= lead * lead * kSpawnSearchRadiusFactor * kSpawnSearchRadiusFactor;
}

bool IsPlacementOccupied(const VehicleList& vehicles, const Vector3& position, native::IVehicle* pendingVehicle)
{
    for (int i = 0; i < vehicles.GetCount(); ++i)
    {
        const auto otherVehicle = vehicles.GetVehicle(i);
        if (otherVehicle.GetNativeObject() == pendingVehicle || !otherVehicle.IsActive())
        {
            continue;
        }
        const auto* other = otherVehicle.GetPosition();
        if (other && CalculateDistanceSquared(position, *other) < kSpawnClearanceMeters * kSpawnClearanceMeters)
        {
            return true;
        }
    }
    return false;
}

bool FindSpawnPosition(
    const IVehicleView& player,
    Vector3& position,
    Vector3& heading,
    native::IVehicle* pendingVehicle,
    SpawnPurpose purpose
)
{
    const bool requested = purpose == SpawnPurpose::Assignment;
    const auto* origin = player.GetPosition();
    Vector3 forward{};
    if (!origin || !player.ComputeHeading(forward))
    {
        return false;
    }
    const auto vehicles = g_pGame->pWorld->GetVehicles();
    RoadNavigation nav;
    bool found = false;
    Vector3 fallbackPosition{}, fallbackHeading{};
    const float speed = player.GetAbsoluteSpeed();
    const float lead = std::clamp(
        std::isfinite(speed) ? speed * kSpawnLeadSeconds : kDefaultSpawnLeadMeters,
        kMinimumSpawnLeadMeters,
        kMaximumSpawnLeadMeters
    );
    for (float factor : kSpawnDistanceFactors)
    {
        if (!nav.Initialize(*origin, forward))
        {
            continue;
        }
        nav.Advance(lead * factor, forward);
        position = nav.GetPosition();
        heading = nav.GetHeading();
        // A curved road may put every candidate outside the forward cone.
        // Foreground assignments need a safe road position, not ambient concealment.
        const bool noticeable = requested
                                    ? IsAssignmentPosition(*origin, position, lead)
                                    : IsNoticeablePosition(player, position, lead * kSpawnSearchRadiusFactor);
        if (!nav.IsValid() || !noticeable || !std::isfinite(heading.x) || !std::isfinite(heading.y) || !std::isfinite(
                heading.z
            ))
        {
            continue;
        }
        if (!IsPlacementOccupied(vehicles, position, pendingVehicle))
        {
            if (requested)
            {
                return true;
            }
            if (!found)
            {
                fallbackPosition = position;
                fallbackHeading = heading;
                found = true;
            }
            // Prefer the next road section behind an obstruction, so the
            // moving car enters view naturally. A clear section is a fallback.
            if (!g_pGame->pPhysics->HasDirectViewBetween(*origin, position))
            {
                fallbackPosition = position;
                fallbackHeading = heading;
                break;
            }
        }
    }
    if (found)
    {
        position = fallbackPosition;
        heading = fallbackHeading;
    }
    return found;
}

std::uint32_t Handle(const IVehicleView& vehicle)
{
    return vehicle.GetSimable().GetHandle();
}
} // namespace

void VehiclePopulation::Reset()
{
    for (auto& entry : m_racers)
    {
        entry.Reset();
    }
    m_milestoneRacer = {};
    m_creationOrder = 0;
    m_wasReady = false;
    m_spawnRequested = false;
    m_nextSpawn = 0;
    m_nextUpdate = 0;
    m_lastPerformanceBand = 0;
}

WorldVehicleRef VehiclePopulation::GetMilestoneRacer() const
{
    for (const auto& racer : m_racers)
    {
        if (racer.handle == m_milestoneRacer.handle && racer.state == RacerState::Active)
        {
            return m_milestoneRacer;
        }
    }
    return {};
}

// Borrowed for one Update call; neither native identities nor position escape it.
struct VehiclePopulation::UpdateFrame
{
    const IVehicleView& player;
    const VehicleList& vehicles;
    const Vector3* origin;
    std::uint32_t now;
    unsigned racerCount;
};

void VehiclePopulation::Update(const IVehicleView& player, bool enabled, bool paused, std::uint32_t now)
{
    if (!PrepareUpdate(player, enabled, paused) || !EnsureNativeSupport() || !BeginScheduledUpdate(now))
    {
        return;
    }
    const auto vehicles = g_pGame->pWorld->GetVehicles();
    const int count = vehicles.GetCount();
    if (!vehicles.IsValid())
    {
        return;
    }
    const auto* origin = player.GetPosition();
    if (!origin)
    {
        return;
    }
    unsigned racers = 0;
    for (int i = 0; i < count; ++i)
    {
        if (vehicles.GetVehicle(i).IsRacer())
        {
            ++racers;
        }
    }
    const UpdateFrame frame{player, vehicles, origin, now, racers};
    UpdateTrackedRacers(frame);
    ScheduleSpawn(frame);
}

void VehiclePopulation::ResetDistanceTimers()
{
    for (auto& entry : m_racers)
    {
        entry.distantSince = 0;
    }
}

bool VehiclePopulation::PrepareUpdate(const IVehicleView& player, bool enabled, bool paused)
{
    const auto race = g_pGame->pRace->GetStatus();
    if (!race.IsValid() || g_pGame->pWorld->IsLoading())
    {
        // Native world teardown owns these cars. Handles must not cross a
        // loading boundary, where the next world may reuse their values.
        Reset();
        return false;
    }
    const bool ready = enabled && race.IsFreeroam() && g_pGame->pWorld->IsAvailable() && player.IsValid() && player.
                       IsActive();
    if (!ready)
    {
        m_wasReady = false;
        ResetDistanceTimers();
        return false; // Never touch outgoing-world objects or spawn in menus/loading.
    }
    if (paused)
    {
        // Keep the spawn deadline; returning from pause must not shorten it.
        ResetDistanceTimers();
        return false;
    }
    return true;
}

bool VehiclePopulation::EnsureNativeSupport()
{
    Population = this;
    static const bool supported = IsSupported();
    if (!supported)
    {
        return false;
    }
    static const bool generationAvailable = OpponentGenerator::IsAvailable();
    static const bool customizationAvailable = VehicleCustomization::IsAvailable();
    static const bool creationAvailable = RacerFactory::IsAvailable();
    if (!generationAvailable || !customizationAvailable || !creationAvailable)
    {
        static bool reported = false;
        if (!reported)
        {
            char message[160]{};
            std::snprintf(
                message,
                sizeof(message),
                "freeroam native API unavailable: generator=%d customization=%d factory=%d",
                generationAvailable,
                customizationAvailable,
                creationAvailable
            );
            Logger::Write(message, true);
            reported = true;
        }
        return false;
    }
    return true;
}

bool VehiclePopulation::BeginScheduledUpdate(std::uint32_t now)
{
    if (!m_wasReady)
    {
        m_nextSpawn = m_spawnRequested ? now : now + kSpawnInterval;
        m_nextUpdate = now;
        m_wasReady = true;
        Logger::Write("freeroam racer population active; spawn interval 30 seconds", true);
    }
    if (!m_spawnRequested && static_cast<std::int32_t>(now - m_nextUpdate) < 0)
    {
        return false;
    }
    if (now - m_nextUpdate > kUpdateDeadlineToleranceMs)
    {
        // HUD ticks may stop entirely in pause/screens; an unobserved gap
        // must not count towards continuous distance/pursuit clearance.
        ResetDistanceTimers();
    }
    m_nextUpdate = now + kUpdateIntervalMs;
    return true;
}

void VehiclePopulation::UpdateTrackedRacers(const UpdateFrame& frame)
{
    for (auto& entry : m_racers)
    {
        UpdateTrackedRacer(entry, frame);
    }
}

void VehiclePopulation::UpdateTrackedRacer(Racer& entry, const UpdateFrame& frame)
{
    if (!entry.handle)
    {
        return;
    }
    IVehicleView vehicle;
    for (int i = 0; i < frame.vehicles.GetCount(); ++i)
    {
        const auto candidate = frame.vehicles.GetVehicle(i);
        if (Handle(candidate) == entry.handle)
        {
            vehicle = candidate;
            break;
        }
    }
    if (!vehicle.IsValid())
    {
        if (entry.handle == m_milestoneRacer.handle)
        {
            m_milestoneRacer = {};
        }
        entry.Reset();
        return;
    }
    if (entry.state == RacerState::Retiring)
    {
        return;
    }
    const RacerVehicle racer(vehicle);
    if (!racer.CanQueryLoading())
    {
        return;
    }
    if (m_spawnRequested && !m_milestoneRacer.handle && entry.state == RacerState::Active && !vehicle.
        IsStoppedOrUnavailable())
    {
        const auto ai = vehicle.GetAIVehiclePtr();
        if (ai.IsValid() && !ai.GetPursuit().IsValid())
        {
            // Reuse a streamed, idle mod-owned racer. Never steal a pursuit
            // participant or an arrested car, and place it on the new road.
            m_milestoneRacer = {entry.handle, g_pGame->pWorld->GetGeneration()};
            entry.state = RacerState::WaitingForRoad;
            entry.nextPlacement = frame.now;
        }
    }
    switch (entry.state)
    {
    case RacerState::Loading:
    case RacerState::WaitingForRoad:
        TryPlaceRacer(entry, vehicle, frame);
        return;
    case RacerState::Active:
        UpdateActiveRacer(entry, vehicle, frame);
        return;
    case RacerState::Empty:
    case RacerState::Retiring:
        return;
    }
}

void VehiclePopulation::TryPlaceRacer(Racer& entry, const IVehicleView& vehicle, const UpdateFrame& frame)
{
    const RacerVehicle racer(vehicle);

    // Promote an already queued new car to the foreground request.
    // It must not block the milestone while remaining an ambient car.
    if (m_spawnRequested && !m_milestoneRacer.handle)
    {
        m_milestoneRacer = {entry.handle, g_pGame->pWorld->GetGeneration()};
    }
    // Deactivate uses native PhysicsMode::None; no driving/rendering
    // between construction and placement. Streaming remains native.
    if (!racer.PrepareForPlacement() || racer.IsLoading())
    {
        return;
    }
    if (entry.state == RacerState::Loading)
    {
        entry.state = RacerState::WaitingForRoad;
        Logger::Write("freeroam racer prepared; waiting for road placement", true);
    }
    if (static_cast<std::int32_t>(frame.now - entry.nextPlacement) < 0)
    {
        return;
    }
    entry.nextPlacement = frame.now + (m_spawnRequested ? kUpdateIntervalMs : kSpawnRetryMs);
    Vector3 position{}, heading{};
    if (!FindSpawnPosition(
        frame.player,
        position,
        heading,
        vehicle.GetNativeObject(),
        m_spawnRequested && entry.handle == m_milestoneRacer.handle ? SpawnPurpose::Assignment : SpawnPurpose::Ambient
    ))
    {
        return; // Keep this prepared car; do not regenerate it.
    }
    if (!racer.PlaceAndStart(position, heading, kSpawnSpeedMetersPerSecond))
    {
        return;
    }
    entry.state = RacerState::Active;
    entry.distantSince = 0;
    m_nextSpawn = frame.now + kSpawnInterval;
    Logger::Write("freeroam racer released on current road; native racer AI started", true);
    return;
}

void VehiclePopulation::UpdateActiveRacer(Racer& entry, const IVehicleView& vehicle, const UpdateFrame& frame)
{
    // Preserve the reserved target until the launch sequence confirms its
    // pursuit; population maintenance must not retire it during retries.
    if (m_spawnRequested && entry.handle == m_milestoneRacer.handle)
    {
        return;
    }
    const auto* position = vehicle.GetPosition();
    const bool distant = position && CalculateDistanceSquared(*frame.origin, *position) > kDespawnDistanceMeters *
                         kDespawnDistanceMeters;
    // Unknown stop state keeps the vehicle protected from retirement.
    const bool stopped = vehicle.IsStoppedOrUnavailable();
    const auto ai = vehicle.GetAIVehiclePtr();
    // Never retire nearby cars, even if AI startup is delayed. Missing
    // AI is not proof of no pursuit; leave that car protected as well.
    if (!distant || stopped || !ai.IsValid() || ai.GetPursuit().IsValid())
    {
        entry.distantSince = 0;
    }
    else if (!entry.distantSince)
    {
        entry.distantSince = frame.now;
    }
    else if (frame.now - entry.distantSince >= kDistantDespawnDelayMs)
    {
        if (vehicle.GetSimable().RequestDespawn())
        {
            entry.state = RacerState::Retiring;
            Logger::Write("freeroam racer retired: beyond 1 km without pursuit for 60 seconds", true);
        }
    }
}

void VehiclePopulation::ScheduleSpawn(const UpdateFrame& frame)
{
    // Keep one identity from construction through confirmed pursuit join.
    if (m_spawnRequested && m_milestoneRacer.handle)
    {
        return;
    }
    if (!m_spawnRequested && std::any_of(
            m_racers.begin(),
            m_racers.end(),
            [](const Racer& racer)
            {
                return racer.state == RacerState::Loading || racer.state == RacerState::WaitingForRoad || racer.state ==
                       RacerState::Retiring;
            }
        ))
    {
        return;
    }
    const bool requested = m_spawnRequested;
    if (static_cast<std::int32_t>(frame.now - m_nextSpawn) < 0)
    {
        return;
    }
    m_nextSpawn = frame.now + (requested ? kUpdateIntervalMs : kSpawnInterval);
    if (frame.racerCount >= MaximumRacers && !requested)
    {
        RetireOldestIdleRacer(frame);
        return;
    }

    auto free = std::find_if(
        m_racers.begin(),
        m_racers.end(),
        [](const Racer& r)
        {
            return r.state == RacerState::Empty;
        }
    );
    if (free == m_racers.end())
    {
        return;
    }
    CreateRacer(*free, requested, frame);
}

void VehiclePopulation::RetireOldestIdleRacer(const UpdateFrame& frame)
{
    // Replace the oldest mod-owned free racer, not the first array slot.
    // Wait for native deletion before reusing its customization/storage.
    Racer* oldest = nullptr;
    IVehicleView retiring;
    for (auto& entry : m_racers)
    {
        if (entry.state != RacerState::Active)
        {
            continue;
        }
        for (int i = 0; i < frame.vehicles.GetCount(); ++i)
        {
            const auto candidate = frame.vehicles.GetVehicle(i);
            if (Handle(candidate) != entry.handle)
            {
                continue;
            }
            const auto ai = candidate.GetAIVehiclePtr();
            if (!ai.IsValid() || ai.GetPursuit().IsValid() || candidate.IsStoppedOrUnavailable())
            {
                continue;
            }
            if (!oldest || entry.order < oldest->order)
            {
                oldest = &entry;
                retiring = candidate;
            }
        }
    }
    if (oldest && retiring.GetSimable().RequestDespawn())
    {
        oldest->state = RacerState::Retiring;
        m_nextSpawn = frame.now;
        Logger::Write("freeroam oldest idle racer retiring before replacement", true);
    }
    return;
}

bool VehiclePopulation::SelectRacerModel(const IVehicleView& player, std::uint32_t& key)
{
    // Each attempt reads the current player's performance. Selection does not
    // reuse a race roster or a pointer saved from an earlier world.
    VehiclePerformance selectionPerformance{};
    if (!player.GetPerformance(selectionPerformance))
    {
        Logger::Write("freeroam model selection deferred: player performance unavailable", true);
        return false;
    }
    selectionPerformance.topSpeed = std::min(selectionPerformance.topSpeed, 1.0f);
    selectionPerformance.handling = std::min(selectionPerformance.handling, 1.0f);
    selectionPerformance.acceleration = std::min(selectionPerformance.acceleration, 1.0f);
    const auto selection = OpponentGenerator::Generate(selectionPerformance, 1u);
    if (selection.status != OpponentGenerationStatus::Success)
    {
        const char* reason = selection.status == OpponentGenerationStatus::NoCandidates
                                 ? "no eligible models"
                                 : selection.status == OpponentGenerationStatus::AllocationFailed
                                 ? "native list allocation failed"
                                 : selection.status == OpponentGenerationStatus::Unsupported
                                 ? "unsupported generator"
                                 : "invalid performance request";
        char message[160]{};
        std::snprintf(message, sizeof(message), "freeroam model selection deferred: %s", reason);
        Logger::Write(message, true);
        return false;
    }
    key = selection.modelKeys.front();
    return true;
}

void VehiclePopulation::CreateRacer(Racer& entry, bool requested, const UpdateFrame& frame)
{
    // Construction failures get a fresh attempt, not a 30-second success delay.
    m_nextSpawn = frame.now + (requested ? kUpdateIntervalMs : kSpawnRetryMs);
    Vector3 position = *frame.origin, heading{};
    if (!frame.player.ComputeHeading(heading))
    {
        return;
    }
    std::uint32_t key = 0;
    if (!SelectRacerModel(frame.player, key))
    {
        return;
    }
    const auto customization = entry.customization.GenerateRandom(key);
    if (customization != VehicleCustomizationStatus::Ready && !requested)
    {
        Logger::Write(
            customization == VehicleCustomizationStatus::Unsupported
                ? "freeroam customization deferred: unsupported native profile"
                : "freeroam customization deferred: selected model has no supported ride",
            true
        );
        return;
    }
    // Freeroam variety is our policy. The game selects actual upgrade levels
    // via MatchPerformance; this rating is NOT the model-selection input.
    const unsigned band = (m_lastPerformanceBand + 1u + GameRandom::GenerateBelow(kPerformanceBandCount - 1u)) %
                          kPerformanceBandCount;
    const float rating = kBasePerformanceRating + kPerformanceRatingStep * static_cast<float>(band);
    const VehiclePerformance desiredPerformance{rating, rating, rating};
    auto creation = RacerFactory::Create(
        key,
        position,
        heading,
        entry.customization,
        desiredPerformance,
        customization != VehicleCustomizationStatus::Ready
    );
    if (requested && creation.status == RacerCreationStatus::NativeFailure && !creation.simable.IsValid())
    {
        // Random customization/performance must not veto a requested pursuit.
        // Retry only a null construction: never duplicate a partly created car.
        creation = RacerFactory::Create(key, position, heading, entry.customization, desiredPerformance, true);
        Logger::Write("milestone racer creation retried with native stock setup", true);
    }
    const auto vehicle = creation.simable.GetVehicle();
    const auto handle = Handle(vehicle);
    if (creation.status != RacerCreationStatus::Created || !handle)
    {
        if (creation.simable.IsValid())
        {
            creation.simable.RequestDespawn();
        }
        const char* reason = creation.status == RacerCreationStatus::Unsupported
                                 ? "unsupported factory"
                                 : creation.status == RacerCreationStatus::InvalidRequest
                                 ? "invalid parameters"
                                 : creation.status == RacerCreationStatus::Created
                                 ? "missing vehicle identity"
                                 : "native constructor rejected request";
        char message[160]{};
        std::snprintf(
            message,
            sizeof(message),
            "freeroam creation deferred: key=%08lX reason=%s",
            static_cast<unsigned long>(key),
            reason
        );
        Logger::Write(message, true);
        return;
    }
    entry.handle = handle;
    entry.order = ++m_creationOrder;
    if (requested)
    {
        m_milestoneRacer = {handle, g_pGame->pWorld->GetGeneration()};
    }
    entry.state = RacerState::Loading;
    entry.nextPlacement = frame.now;
    RacerVehicle(vehicle).Deactivate();
    entry.distantSince = 0;
    m_lastPerformanceBand = band;
    m_nextSpawn = frame.now + kSpawnInterval;
    static constexpr std::size_t kMessageCapacity = 128;
    char message[kMessageCapacity]{};
    std::snprintf(
        message,
        sizeof(message),
        "freeroam tuned opponent queued: key=%08lX handle=%08lX rating=%.2f",
        static_cast<unsigned long>(key),
        static_cast<unsigned long>(handle),
        rating
    );
    Logger::Write(message, true);
}

bool VehiclePopulation::KeepsVehicle(const IVehicleView& vehicle) const
{
    const auto handle = Handle(vehicle);
    return handle && std::any_of(
               m_racers.begin(),
               m_racers.end(),
               [handle](const Racer& racer)
               {
                   return racer.handle == handle && racer.state != RacerState::Retiring;
               }
           );
}
} // namespace cpa
