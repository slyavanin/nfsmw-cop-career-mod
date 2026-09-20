#include "world/vehicle_population.hpp"
#include "nfs/vehicle_list.hpp"
#include "nfs/opponent_generator.hpp"
#include "nfs/racer_factory.hpp"
#include "game/game.hpp"
#include "nfs/mw05/types.hpp"

#include <cstddef>
#include "nfs/mw05/virtual_slots.hpp"
#include "nfs/mw05/constants.hpp"
#include "nfs/mw05/layouts.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "core/calling_conventions.hpp"
#include "core/code_patch.hpp"
#include "core/game_memory.hpp"
#include "core/logger.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/race_status.hpp"

namespace cpa
{
using namespace nfs;

namespace
{
constexpr std::size_t kSignatureByteCount = 16;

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
// Verified against installed PE32, base 400000h, SHA256
// 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
constexpr std::uintptr_t kConstructRoadNav = 0x77B9E0;
constexpr std::uintptr_t kDestroyRoadNav = 0x76E220;
constexpr std::uintptr_t kInitRoadNav = 0x7862D0;
constexpr std::uintptr_t kAdvanceRoadNav = 0x77BBA0;
constexpr std::uintptr_t kStartRacer = 0x423010;
constexpr std::uintptr_t kSetVehicleOnGround = 0x685810;
constexpr std::uintptr_t kDeactivateVehicle = 0x6693C0;
constexpr std::uint32_t kSpawnInterval = 30000;
constexpr std::uintptr_t kRandom = 0x45DA30;
VehiclePopulation* Population = nullptr;

using CacheQuery = int(CPA_THISCALL*)(void*, void*, void*);

int CPA_FASTCALL QueryRaceVehicleCache(void* self, void*, native::IVehicle* vehicle, void* requester)
{
    const auto race = g_pGame->pRace->GetStatus();
    if (Population && race.IsFreeroam() && g_pGame->pWorld->IsAvailable() && Population->KeepsVehicle(
            IVehicleView(vehicle)
        ))
    {
        // VCR_WANT = 0. 6879CCh queries registered caches; a zero return
        // removes this car/model from the eviction candidates before sorting.
        return 0;
    }
    return reinterpret_cast<CacheQuery>(GameMemory::Rebase(game::address::function::QueryRaceVehicleCache))(
        self,
        vehicle,
        requester
    );
}

template <typename Function>
Function Native(std::uintptr_t address)
{
    return reinterpret_cast<Function>(GameMemory::Rebase(address));
}

bool Supported()
{
    if (GameMemory::ImageBase() != game::address::PreferredImageBase)
    {
        Logger::Write("freeroam racers disabled: unsupported image base", true);
        return false;
    }
    struct Signature
    {
        std::uintptr_t address;
        std::uint8_t bytes[kSignatureByteCount];
    };
    static constexpr Signature signatures[] = {
        {kRandom, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x85, 0xf6, 0x75, 0x04, 0x33, 0xc0, 0x5e, 0xc3, 0x8b, 0x0d, 0xe0}},
        {
            game::address::function::QueryRaceVehicleCache,
            {0x55, 0x8b, 0xe9, 0x83, 0xbd, 0x60, 0x19, 0, 0, 0x01, 0x56, 0x74, 0x69, 0x8a, 0x85, 0x48}
        },
        {kConstructRoadNav, {0x6a, 0xff, 0x68, 0x4a, 0x1c, 0x88, 0, 0x64, 0xa1, 0, 0, 0, 0, 0x50, 0x64, 0x89}},
        {kDestroyRoadNav, {0x6a, 0xff, 0x68, 0xda, 0x19, 0x88, 0, 0x64, 0xa1, 0, 0, 0, 0, 0x50, 0x64, 0x89}},
        {
            kInitRoadNav,
            {0x8b, 0x54, 0x24, 0x10, 0x53, 0x8b, 0x5c, 0x24, 0x08, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x14, 0x8b}
        },
        {
            kAdvanceRoadNav,
            {0x83, 0xec, 0x08, 0x56, 0x8b, 0xf1, 0x8a, 0x46, 0x50, 0x84, 0xc0, 0x0f, 0x84, 0x10, 0x01, 0}
        },
        {kStartRacer, {0x53, 0x55, 0x56, 0x8b, 0xf1, 0x8b, 0x8e, 0xf4, 0xf8, 0xff, 0xff, 0x85, 0xc9, 0x8d, 0x9e, 0x3c}},
    };
    for (const auto& signature : signatures)
    {
        const auto* code = Native<const void*>(signature.address);
        if (!GameMemory::IsExecutableAddress(code) || !GameMemory::IsReadable(code, sizeof(signature.bytes)) ||
            std::memcmp(code, signature.bytes, sizeof(signature.bytes)) != 0)
        {
            Logger::Write("freeroam racers disabled: native generator profile mismatch", true);
            return false;
        }
    }
    // IVehicle slots 26/33 in PVehicle table 8AA828; placement consumes
    // position then heading (ret 8). Deactivate selects physics mode zero.
    static constexpr std::uint8_t placement[] = {0x6a, 0xff, 0x64, 0xa1, 0, 0, 0, 0, 0x68, 0x58, 0xb7, 0x87, 0};
    static constexpr std::uint8_t deactivate[] = {0x8b, 0x01, 0x6a, 0, 0xff, 0x50, 0x34, 0xc3};
    if (!GameMemory::MatchesCode(kSetVehicleOnGround, placement) || !GameMemory::MatchesCode(
            kDeactivateVehicle,
            deactivate
        ))
    {
        Logger::Write("freeroam racers disabled: staged placement profile mismatch", true);
        return false;
    }
    // GRaceStatus IVehicleCache::OnQueryVehicleCache. Preserve the native
    // policy for every vehicle not owned by this population and outside
    // freeroam. Do not detour Kill: world teardown and arrests still own it.
    const auto original = GameMemory::Rebase(game::address::function::QueryRaceVehicleCache);
    const auto replacement = reinterpret_cast<std::uintptr_t>(&QueryRaceVehicleCache);
    if (!CodePatcher::Patch(
        game::address::vtable::RaceVehicleCacheQuerySlot,
        reinterpret_cast<const std::uint8_t*>(&original),
        reinterpret_cast<const std::uint8_t*>(&replacement),
        sizeof(void*),
        false
    ))
    {
        Logger::Write("freeroam racers disabled: vehicle cache protection unavailable", true);
        return false;
    }
    return true;
}

bool NoticeablePosition(const IVehicleView& player, const Vector3& position, float maximumDistance)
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
           0.001f && (dx * forward.x + dz * forward.z) >= 0.3f * distance * length;
}

bool SpawnPosition(
    const IVehicleView& player,
    Vector3& position,
    Vector3& heading,
    native::IVehicle* pendingVehicle = nullptr
)
{
    const auto* origin = player.GetPosition();
    Vector3 forward{};
    if (!origin || !player.ComputeHeading(forward))
    {
        return false;
    }
    const auto vehicles = g_pGame->pWorld->GetVehicles();
    alignas(game::layout::NativeVectorAlignment) std::uint8_t nav[game::layout::RoadNavSize]{};
    Native<void(CPA_THISCALL*)(void*)>(kConstructRoadNav)(nav);
    game::Field<int>(nav, game::layout::RoadNavType) = game::vehicle_parameter::RoadNavDirection;
    bool found = false;
    Vector3 fallbackPosition{}, fallbackHeading{};
    const float speed = player.GetAbsoluteSpeed();
    const float lead = std::clamp(std::isfinite(speed) ? speed * 3.0f : 140.0f, 110.0f, 240.0f);
    for (float factor : kSpawnDistanceFactors)
    {
        // InitAtPoint returns no success flag; +50h is the authoritative validity.
        using Init = void(CPA_THISCALL*)(void*, const Vector3*, const Vector3*, bool, float);
        Native<Init>(kInitRoadNav)(nav, origin, &forward, false, 1.0f);
        if (!game::Field<std::uint8_t>(nav, game::layout::RoadNavValid))
        {
            continue;
        }
        Native<void(CPA_THISCALL*)(void*, float, const Vector3*, float)>(kAdvanceRoadNav)(
            nav,
            lead * factor,
            &forward,
            0.0f
        );
        position = game::Field<Vector3>(nav, game::layout::RoadNavPosition);
        heading = game::Field<Vector3>(nav, game::layout::RoadNavHeading);
        if (!game::Field<std::uint8_t>(nav, game::layout::RoadNavValid) || !NoticeablePosition(
                player,
                position,
                lead * 1.6f
            ) || !std::isfinite(heading.x) || !std::isfinite(heading.y) || !std::isfinite(heading.z))
        {
            continue;
        }
        bool occupied = false;
        for (int i = 0; i < vehicles.GetCount(); ++i)
        {
            const auto otherVehicle = vehicles.GetVehicle(i);
            if (otherVehicle.GetNativeObject() == pendingVehicle || !otherVehicle.IsActive())
            {
                continue;
            }
            const auto* other = otherVehicle.GetPosition();
            if (other && DistanceSquared(position, *other) < kSpawnClearanceMeters * kSpawnClearanceMeters)
            {
                occupied = true;
                break;
            }
        }
        if (!occupied)
        {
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
    Native<void(CPA_THISCALL*)(void*)>(kDestroyRoadNav)(nav);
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

WorldVehicleRef VehiclePopulation::MilestoneRacer() const
{
    for (const auto& racer : m_racers)
        if (racer.handle == m_milestoneRacer.handle && racer.state == RacerState::Active)
            return m_milestoneRacer;
    return {};
}

void VehiclePopulation::Update(const IVehicleView& player, bool enabled, bool paused, std::uint32_t now)
{
    const auto race = g_pGame->pRace->GetStatus();
    if (!race.IsValid() || g_pGame->pWorld->IsLoading())
    {
        // Native world teardown owns these cars. Handles must not cross a
        // loading boundary, where the next world may reuse their values.
        Reset();
        return;
    }
    const bool ready = enabled && race.IsFreeroam() && g_pGame->pWorld->IsAvailable() && player.IsValid() && player.
                       IsActive();
    if (!ready)
    {
        m_wasReady = false;
        for (auto& entry : m_racers)
        {
            entry.distantSince = 0;
        }
        return; // Never touch outgoing-world objects or spawn in menus/loading.
    }
    if (paused)
    {
        // Keep the spawn deadline; returning from pause must not shorten it.
        for (auto& entry : m_racers)
        {
            entry.distantSince = 0;
        }
        return;
    }
    Population = this;
    static const bool supported = Supported();
    if (!supported)
    {
        return;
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
        return;
    }
    if (!m_wasReady)
    {
        m_nextSpawn = now + kSpawnInterval;
        m_nextUpdate = now;
        m_wasReady = true;
        Logger::Write("freeroam racer population active; spawn interval 30 seconds", true);
    }
    if (static_cast<std::int32_t>(now - m_nextUpdate) < 0)
    {
        return;
    }
    if (now - m_nextUpdate > kUpdateDeadlineToleranceMs)
    {
        // HUD ticks may stop entirely in pause/screens; an unobserved gap
        // must not count towards continuous distance/pursuit clearance.
        for (auto& entry : m_racers)
        {
            entry.distantSince = 0;
        }
    }
    m_nextUpdate = now + kUpdateIntervalMs;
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
        using Driver = int(CPA_THISCALL*)(void*);
        const auto get = GameMemory::VirtualFunction<Driver>(vehicles.GetIdentity(i), game::slot::VehicleDriverClass);
        if (get && get(vehicles.GetIdentity(i)) == game::vehicle_parameter::RacerDriverClass)
        {
            ++racers;
        }
    }
    for (auto& entry : m_racers)
    {
        if (!entry.handle)
        {
            continue;
        }
        IVehicleView vehicle;
        for (int i = 0; i < count; ++i)
        {
            const auto candidate = vehicles.GetVehicle(i);
            if (Handle(candidate) == entry.handle)
            {
                vehicle = candidate;
                break;
            }
        }
        if (!vehicle.IsValid())
        {
            if (entry.handle == m_milestoneRacer.handle) m_milestoneRacer = {};
            entry.Reset();
            continue;
        }
        if (entry.state == RacerState::Retiring)
        {
            continue;
        }
        void* object = vehicle.GetNativeObject();
        using Predicate = bool(CPA_THISCALL*)(void*);
        const auto loading = GameMemory::VirtualFunction<Predicate>(object, game::slot::VehicleLoading);
        if (!loading)
        {
            continue;
        }
        if (entry.state == RacerState::Loading || entry.state == RacerState::WaitingForRoad)
        {
            // Promote an already queued new car to the foreground request.
            // It must not block the milestone while remaining an ambient car.
            if (m_spawnRequested && !m_milestoneRacer.handle)
                m_milestoneRacer = {entry.handle, g_pGame->pWorld->GetGeneration()};
            // Deactivate uses native PhysicsMode::None; no driving/rendering
            // between construction and placement. Streaming remains native.
            const auto deactivate = GameMemory::VirtualFunction<void(CPA_THISCALL*)(void*)>(
                object,
                game::slot::VehicleDeactivate
            );
            if (!deactivate)
            {
                continue;
            }
            if (vehicle.IsActive())
            {
                deactivate(object);
            }
            if (loading(object))
            {
                continue;
            }
            if (entry.state == RacerState::Loading)
            {
                entry.state = RacerState::WaitingForRoad;
                Logger::Write("freeroam racer prepared; waiting for road placement", true);
            }
            if (static_cast<std::int32_t>(now - entry.nextPlacement) < 0)
            {
                continue;
            }
            entry.nextPlacement = now + kSpawnRetryMs;
            Vector3 position{}, heading{};
            if (!SpawnPosition(player, position, heading, vehicle.GetNativeObject()))
            {
                continue; // Keep this prepared car; do not regenerate it.
            }
            void* racer = vehicle.FindInterface(game::address::function::GetRacerInterfaceHandle);
            using Start = void(CPA_THISCALL*)(void*, int);
            using Place = bool(CPA_THISCALL*)(void*, const Vector3*, const Vector3*);
            const auto start = GameMemory::VirtualFunction<Start>(racer, game::slot::RacerStart);
            const auto activate = GameMemory::VirtualFunction<void(CPA_THISCALL*)(void*)>(
                object,
                game::slot::VehicleActivate
            );
            const auto place = GameMemory::VirtualFunction<Place>(object, game::slot::VehicleSetOnGround);
            const auto speed = GameMemory::VirtualFunction<void(CPA_THISCALL*)(void*, float)>(
                object,
                game::slot::VehicleSetSpeed
            );
            if (start != Native<Start>(kStartRacer) || !activate || !place || !speed)
            {
                continue;
            }
            // SetVehicleOnGround requires active physics. Activation, placement
            // and AI start occur in one gameplay callback, before rendering.
            activate(object);
            if (!place(object, &position, &heading))
            {
                deactivate(object);
                continue;
            }
            start(racer, 0);
            speed(object, kSpawnSpeedMetersPerSecond);
            entry.state = RacerState::Active;
            entry.distantSince = 0;
            m_nextSpawn = now + kSpawnInterval;
            Logger::Write("freeroam racer released on current road; native racer AI started", true);
            continue;
        }
        // Preserve the reserved target until the launch sequence confirms its
        // pursuit; population maintenance must not retire it during retries.
        if (m_spawnRequested && entry.handle == m_milestoneRacer.handle) continue;
        const auto* position = vehicle.GetPosition();
        const bool distant = position && DistanceSquared(*origin, *position) > kDespawnDistanceMeters *
                             kDespawnDistanceMeters;
        const auto getStop = GameMemory::VirtualFunction<std::uint8_t(CPA_THISCALL*)(void*)>(
            object,
            game::slot::VehicleVisible
        );
        // Arrest handling owns its stopped car and its 60-second lifetime.
        const bool stopped = !getStop || getStop(object) != 0;
        const auto ai = vehicle.GetAIVehiclePtr();
        // Never retire nearby cars, even if AI startup is delayed. Missing
        // AI is not proof of no pursuit; leave that car protected as well.
        if (!distant || stopped || !ai.IsValid() || ai.GetPursuit().IsValid())
        {
            entry.distantSince = 0;
        }
        else if (!entry.distantSince)
        {
            entry.distantSince = now;
        }
        else if (now - entry.distantSince >= kDistantDespawnDelayMs)
        {
            if (vehicle.GetSimable().RequestDespawn())
            {
                entry.state = RacerState::Retiring;
                Logger::Write("freeroam racer retired: beyond 1 km without pursuit for 60 seconds", true);
            }
        }

    }
    // Keep one identity from construction through confirmed pursuit join.
    if (m_spawnRequested && m_milestoneRacer.handle) return;
    if (std::any_of(
        m_racers.begin(),
        m_racers.end(),
        [](const Racer& racer)
        {
            return racer.state == RacerState::Loading || racer.state == RacerState::WaitingForRoad ||
                   racer.state == RacerState::Retiring;
        }
    ))
    {
        return;
    }
    const bool requested = m_spawnRequested;
    if (static_cast<std::int32_t>(now - m_nextSpawn) < 0)
    {
        return;
    }
    m_nextSpawn = now + kSpawnInterval;
    if (racers >= MaximumRacers)
    {
        if (requested) m_nextSpawn = now + kSpawnRetryMs;
        // Replace the oldest mod-owned free racer, not the first array slot.
        // Wait for native deletion before reusing its customization/storage.
        Racer* oldest = nullptr;
        IVehicleView retiring;
        for (auto& entry : m_racers)
        {
            if (entry.state != RacerState::Active) continue;
            for (int i = 0; i < count; ++i)
            {
                const auto candidate = vehicles.GetVehicle(i);
                if (Handle(candidate) != entry.handle) continue;
                const auto ai = candidate.GetAIVehiclePtr();
                const auto stop = GameMemory::VirtualFunction<std::uint8_t(CPA_THISCALL*)(void*)>(
                    candidate.GetNativeObject(), game::slot::VehicleVisible);
                if (!ai.IsValid() || ai.GetPursuit().IsValid() || !stop || stop(candidate.GetNativeObject()) != 0)
                    continue;
                if (!oldest || entry.order < oldest->order) { oldest = &entry; retiring = candidate; }
            }
        }
        if (oldest && retiring.GetSimable().RequestDespawn())
        {
            oldest->state = RacerState::Retiring;
            m_nextSpawn = now;
            Logger::Write("freeroam oldest idle racer retiring before replacement", true);
        }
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
    // Construction failures get a fresh attempt, not a 30-second success delay.
    m_nextSpawn = now + kSpawnRetryMs;
    Vector3 position = *origin, heading{};
    if (!player.ComputeHeading(heading))
    {
        return;
    }
    // Each attempt reads the current player's performance. Selection does not
    // reuse a race roster or a pointer saved from an earlier world.
    VehiclePerformance selectionPerformance{};
    if (!player.GetPerformance(selectionPerformance))
    {
        Logger::Write("freeroam model selection deferred: player performance unavailable", true);
        return;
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
        return;
    }
    const auto key = selection.modelKeys.front();
    const auto customization = free->customization.GenerateRandom(key);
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
    const unsigned band = (m_lastPerformanceBand + 1u + Native<unsigned(CPA_CDECL*)(unsigned)>(kRandom)(3u)) % 4u;
    const float rating = 0.15f + 0.25f * static_cast<float>(band);
    const VehiclePerformance desiredPerformance{rating, rating, rating};
    auto creation = RacerFactory::Create(key, position, heading, free->customization, desiredPerformance,
        customization != VehicleCustomizationStatus::Ready);
    if (requested && creation.status == RacerCreationStatus::NativeFailure && !creation.simable.IsValid())
    {
        // Random customization/performance must not veto a requested pursuit.
        // Retry only a null construction: never duplicate a partly created car.
        creation = RacerFactory::Create(key, position, heading, free->customization, desiredPerformance, true);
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
    free->handle = handle;
    free->order = ++m_creationOrder;
    if (requested) m_milestoneRacer = {handle, g_pGame->pWorld->GetGeneration()};
    free->state = RacerState::Loading;
    free->nextPlacement = now;
    const auto deactivate = GameMemory::VirtualFunction<void(CPA_THISCALL*)(void*)>(
        vehicle.GetNativeObject(),
        game::slot::VehicleDeactivate
    );
    if (deactivate)
    {
        deactivate(vehicle.GetNativeObject());
    }
    free->distantSince = 0;
    m_lastPerformanceBand = band;
    m_nextSpawn = now + kSpawnInterval;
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
