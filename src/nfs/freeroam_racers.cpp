#include "nfs/freeroam_racers.hpp"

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

namespace cpa::nfs
{
namespace
{
constexpr std::size_t kSignatureByteCount = 16;

constexpr float kSpawnAdvanceMeters = 180.0f;
constexpr float kMinimumSpawnDistanceMeters = 80.0f;
constexpr float kSpawnSpeedMetersPerSecond = 25.0f;
constexpr float kDespawnDistanceMeters = 1000.0f;
constexpr float kSpawnClearanceMeters = 15.0f;
constexpr std::uint32_t kUpdateDeadlineToleranceMs = 1000;
constexpr std::uint32_t kUpdateIntervalMs = 250;
constexpr std::uint32_t kDistantDespawnDelayMs = 60000;
constexpr std::size_t kVehicleSnapshotCapacity = 512;
} // namespace

namespace
{
// Verified against installed PE32, base 400000h, SHA256
// 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
// InitRacers calls 61D8E0 with (native key list, count, performance).
// It filters RandomOpponent, shuffles candidates and owns no returned cars.
constexpr std::uintptr_t kGenerateOpponents = 0x61D8E0;
constexpr std::uintptr_t kCreateListNode = 0x60C820;
constexpr std::uintptr_t kDestroyList = 0x60C840;
constexpr std::uintptr_t kConstructRoadNav = 0x77B9E0;
constexpr std::uintptr_t kDestroyRoadNav = 0x76E220;
constexpr std::uintptr_t kInitRoadNav = 0x7862D0;
constexpr std::uintptr_t kAdvanceRoadNav = 0x77BBA0;
constexpr std::uintptr_t kConstructVehicle = 0x689820;
constexpr std::uintptr_t kInitVehicleParamType = 0x4040F0;
constexpr std::uintptr_t kStartRacer = 0x423010;
constexpr std::uint32_t kSpawnInterval = 30000;
CFreeroamRacers* Population = nullptr;

using CacheQuery = int(CPA_THISCALL*)(void*, void*, void*);

int CPA_FASTCALL QueryRaceVehicleCache(void* self, void*, void* vehicle, void* requester)
{
    const auto race = GRaceStatusView::Get();
    if (Population && race.IsFreeroam() && race.IsDrivingSessionActive() && Population->KeepsVehicle(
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
        {
            game::address::function::QueryRaceVehicleCache,
            {0x55, 0x8b, 0xe9, 0x83, 0xbd, 0x60, 0x19, 0, 0, 0x01, 0x56, 0x74, 0x69, 0x8a, 0x85, 0x48}
        },
        {kGenerateOpponents, {0x6a, 0xff, 0x68, 0x58, 0x69, 0x87, 0, 0x64, 0xa1, 0, 0, 0, 0, 0x50, 0x64, 0x89}},
        {kCreateListNode, {0x6a, 0, 0x6a, 0x0c, 0xb9, 0x30, 0x5b, 0x92, 0, 0xe8, 0xa2, 0x61, 0xfc, 0xff, 0x85, 0xc0}},
        {
            kDestroyList,
            {0x56, 0x8b, 0xf1, 0xe8, 0xf8, 0xfc, 0xff, 0xff, 0x8b, 0x46, 0x04, 0x85, 0xc0, 0x74, 0x0f, 0x6a}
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
        {kConstructVehicle, {0x64, 0xa1, 0, 0, 0, 0, 0x6a, 0xff, 0x68, 0x7c, 0xbd, 0x87, 0, 0x50, 0x64, 0x89}},
        {kInitVehicleParamType, {0x64, 0xa1, 0, 0, 0, 0, 0x8a, 0x0d, 0xfc, 0xd8, 0x90, 0, 0x6a, 0xff, 0x68, 0xee}},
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

struct KeyNode
{
    KeyNode* next;
    KeyNode* previous;
    std::uint32_t key;
};

struct KeyList
{
    std::uint32_t allocator = 0;
    KeyNode* head = nullptr;
    std::uint32_t size = 0;
};

static_assert(sizeof(KeyList) == 12);

std::uint32_t GenerateKey(const IVehicleView& player)
{
    Vector3 performance{};
    using GetPerformance = bool(CPA_THISCALL*)(void*, Vector3*);
    const auto get = GameMemory::VirtualFunction<GetPerformance>(
        player.GetNativeObject(),
        game::slot::VehiclePerformance
    );
    if (!get || !get(player.GetNativeObject(), &performance) || !std::isfinite(performance.x) || !std::isfinite(
            performance.y
        ) || !std::isfinite(performance.z))
    {
        return 0;
    }
    KeyList list{};
    list.head = Native<KeyNode*(CPA_CDECL*)()>(kCreateListNode)();
    if (!list.head)
    {
        return 0;
    }
    using Generate = bool(CPA_CDECL*)(KeyList*, unsigned, const Vector3*);
    const bool generated = Native<Generate>(kGenerateOpponents)(&list, 1, &performance);
    const auto key = generated && list.size && list.head->next != list.head ? list.head->next->key : 0;
    Native<void(CPA_THISCALL*)(KeyList*)>(kDestroyList)(&list);
    return key;
}

float DistanceSquared(const Vector3& a, const Vector3& b)
{
    const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return x * x + y * y + z * z;
}

bool SpawnPosition(const IVehicleView& player, Vector3& position, Vector3& heading)
{
    const auto* origin = player.GetPosition();
    if (!origin || !player.ComputeHeading(heading))
    {
        return false;
    }
    alignas(game::layout::NativeVectorAlignment) std::uint8_t nav[game::layout::RoadNavSize]{};
    Native<void(CPA_THISCALL*)(void*)>(kConstructRoadNav)(nav);
    game::Field<int>(nav, game::layout::RoadNavType) = game::vehicle_parameter::RoadNavDirection;
    // kTypeDirection, as in InitRacers.
    // 7862D0h -> 777D30h -> 76EC70h leaves AL equal to bCookieTrail
    // on the ordinary successful path. It is not a boolean success result.
    // InitAtPoint writes fValid (+50h) on both success and failure.
    using Init = void(CPA_THISCALL*)(void*, const Vector3*, const Vector3*, bool, float);
    Native<Init>(kInitRoadNav)(nav, origin, &heading, false, 1.0f);
    bool valid = game::Field<std::uint8_t>(nav, game::layout::RoadNavValid) != 0;
    if (valid)
    {
        // Native ret 0Ch: distance, optional direction, time step. A zero
        // time step takes the ordinary road advance branch used by InitRacers.
        Native<void(CPA_THISCALL*)(void*, float, const Vector3*, float)>(kAdvanceRoadNav)(
            nav,
            kSpawnAdvanceMeters,
            &heading,
            0.0f
        );
        position = game::Field<Vector3>(nav, game::layout::RoadNavPosition);
        heading = game::Field<Vector3>(nav, game::layout::RoadNavHeading);
        valid = game::Field<std::uint8_t>(nav, game::layout::RoadNavValid) != 0 && std::isfinite(position.x) &&
                std::isfinite(position.y) && std::isfinite(position.z) && std::isfinite(heading.x) &&
                std::isfinite(heading.y) && std::isfinite(heading.z) && DistanceSquared(*origin, position) >=
                kMinimumSpawnDistanceMeters * kMinimumSpawnDistanceMeters;
    }
    Native<void(CPA_THISCALL*)(void*)>(kDestroyRoadNav)(nav);
    return valid;
}

struct SimParam
{
    std::uint32_t type = 0;
    std::uint32_t name = game::vehicle_parameter::Name;
    void* data = nullptr;
    std::uint32_t padding = 0;
};

struct VehicleParams
{
    SimParam base{};
    int driverClass = game::vehicle_parameter::RacerDriverClass;
    std::uint32_t key = 0;
    const Vector3* direction = nullptr;
    const Vector3* position = nullptr;
    void* customization = nullptr;
    void* cache = nullptr;
    void* performance = nullptr;
    std::uint32_t flags = game::vehicle_parameter::SnapToGroundAndCalculatePerformance;
    // SnapToGround | CalcPerformance; NOT
    // pre-spooled.
};

static_assert(sizeof(SimParam) == game::layout::SimParamSize);
static_assert(sizeof(VehicleParams) == game::layout::VehicleParamsSize);

std::uint32_t Handle(const IVehicleView& vehicle)
{
    auto* simable = vehicle.GetSimable().GetNativeObject();
    return GameMemory::IsReadable(simable, game::layout::SimableHandleExtent)
               ? game::Field<std::uint32_t>(simable, game::layout::SimableHandle)
               : 0;
}

// Snapshot the complete native list, including cars still loading. Counting
// only visible/audio vehicles would repeatedly create cars during streaming.
bool Snapshot(std::array<void*, kVehicleSnapshotCapacity>& vehicles, int& count)
{
    const auto* list = Native<const std::uint8_t*>(game::address::global::ActiveVehicleList);
    if (!GameMemory::IsReadable(list, game::layout::ActiveVehicleListSize))
    {
        return false;
    }
    count = game::Field<const int>(list, game::layout::ActiveVehicleListCount);
    auto** items = game::Field<void** const>(list, game::layout::ActiveVehicleListData);
    if (count < 0 || count > static_cast<int>(vehicles.size()) || (count && !GameMemory::IsReadable(
                                                                       items,
                                                                       count * sizeof(void*)
                                                                   )))
    {
        return false;
    }
    if (count)
    {
        std::copy_n(items, count, vehicles.begin());
    }
    return true;
}
} // namespace

void CFreeroamRacers::Update(const IVehicleView& player, bool enabled, bool paused, std::uint32_t now)
{
    const auto race = GRaceStatusView::Get();
    if (!race.IsValid() || race.IsLoading())
    {
        // Native world teardown owns these cars. Handles must not cross a
        // loading boundary, where the next world may reuse their values.
        m_racers = {};
        m_wasReady = false;
        return;
    }
    const bool ready = enabled && race.IsFreeroam() && race.IsDrivingSessionActive() && player.IsValid() && player.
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
    std::array<void*, kVehicleSnapshotCapacity> vehicles{};
    int count = 0;
    if (!Snapshot(vehicles, count))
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
        const auto get = GameMemory::VirtualFunction<Driver>(vehicles[i], game::slot::VehicleDriverClass);
        if (get && get(vehicles[i]) == game::vehicle_parameter::RacerDriverClass)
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
            const IVehicleView candidate(vehicles[i]);
            if (Handle(candidate) == entry.handle)
            {
                vehicle = candidate;
                break;
            }
        }
        if (!vehicle.IsValid())
        {
            entry = {};
            continue;
        }
        if (entry.retiring)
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
        if (!entry.started && !loading(object))
        {
            void* racer = vehicle.FindInterface(game::address::function::GetRacerInterfaceHandle); // IRacer
            using Start = void(CPA_THISCALL*)(void*, int);
            const auto start = GameMemory::VirtualFunction<Start>(racer, game::slot::RacerStart);
            const auto activate = GameMemory::VirtualFunction<void(CPA_THISCALL*)(void*)>(
                object,
                game::slot::VehicleActivate
            );
            const auto speed = GameMemory::VirtualFunction<void(CPA_THISCALL*)(void*, float)>(
                object,
                game::slot::VehicleSetSpeed
            );
            if (start == Native<Start>(kStartRacer) && activate && speed)
            {
                activate(object);
                start(racer, 0); // STYLE_RACING; no temporary race/GRacerInfo binding.
                speed(object, kSpawnSpeedMetersPerSecond);
                entry.started = true;
                Logger::Write("freeroam racer loaded and native racer AI started", true);
            }
        }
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
            entry.retiring = vehicle.GetSimable().RequestDespawn();
            if (entry.retiring)
            {
                Logger::Write("freeroam racer retired: beyond 1 km without pursuit for 60 seconds", true);
            }
        }
    }
    if (static_cast<std::int32_t>(now - m_nextSpawn) < 0)
    {
        return;
    }
    m_nextSpawn = now + kSpawnInterval;
    if (racers >= m_racers.size())
    {
        Logger::Write("freeroam spawn deferred: native racer population at limit", true);
        return;
    }
    auto free = std::find_if(
        m_racers.begin(),
        m_racers.end(),
        [](const Racer& r)
        {
            return r.handle == 0;
        }
    );
    if (free == m_racers.end())
    {
        return;
    }
    Vector3 position{}, heading{};
    if (!SpawnPosition(player, position, heading))
    {
        Logger::Write("freeroam spawn deferred: no valid road position at safe distance", true);
        return;
    }
    // Reject occupied locations before construction, including pending cars.
    for (int i = 0; i < count; ++i)
    {
        const auto* other = IVehicleView(vehicles[i]).GetPosition();
        if (other && DistanceSquared(position, *other) < kSpawnClearanceMeters * kSpawnClearanceMeters)
        {
            Logger::Write("freeroam spawn deferred: road position occupied", true);
            return;
        }
    }
    const auto key = GenerateKey(player);
    if (!key)
    {
        Logger::Write("freeroam generator returned no eligible opponents; retry deferred", true);
        return;
    }
    VehicleParams params{};
    params.base.data = &params;
    params.key = key;
    params.position = &position;
    params.direction = &heading;
    Native<void(CPA_CDECL*)(void*)>(kInitVehicleParamType)(&params);
    const ISimableView simable(Native<void*(CPA_CDECL*)(SimParam)>(kConstructVehicle)(params.base));
    const auto vehicle = simable.GetVehicle();
    const auto handle = Handle(vehicle);
    if (!handle)
    {
        if (simable.IsValid())
        {
            simable.RequestDespawn();
        }
        Logger::Write("freeroam native vehicle construction failed; retry deferred", true);
        return;
    }
    *free = {handle, false, false, 0};
    static constexpr std::size_t kMessageCapacity = 128;
    char message[kMessageCapacity]{};
    std::snprintf(
        message,
        sizeof(message),
        "freeroam native opponent queued: key=%08lX handle=%08lX",
        static_cast<unsigned long>(key),
        static_cast<unsigned long>(handle)
    );
    Logger::Write(message, true);
}

bool CFreeroamRacers::KeepsVehicle(const IVehicleView& vehicle) const
{
    const auto handle = Handle(vehicle);
    return handle && std::any_of(
               m_racers.begin(),
               m_racers.end(),
               [handle](const Racer& racer)
               {
                   return racer.handle == handle && !racer.retiring;
               }
           );
}
} // namespace cpa::nfs
