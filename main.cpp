#include <windows.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "game_memory.hpp"

namespace {

constexpr int kPlayModeRacing = 1;
constexpr int kDefaultSirenOn = 1;
constexpr DWORD kDefaultRetargetIntervalMs = 250;
constexpr int kMaxRaceEntries = 16;
constexpr int kMaxActiveVehicleComponents = 128;
constexpr float kMinimumSirenTimeScale = 0.0625f;
constexpr float kMaximumSirenTimeScale = 4.0f;
constexpr float kCentsPerOctave = 1200.0f;
constexpr DWORD kTargetMessageRefreshMs = 250;
constexpr DWORD kDebugTargetRefreshMs = 2000;

constexpr std::uint8_t kExpectedSetCopGoalPrologue[] = {
    0x53, 0x8B, 0xD9, 0x8B, 0x83, 0xF4, 0xF8, 0xFF, 0xFF
};
constexpr std::uint8_t kExpectedInitializeCarSfxPrologue[] = {
    0x8B, 0x44, 0x24, 0x04, 0x56, 0x8B, 0xF1
};
constexpr std::uint8_t kExpectedBuildAudioSnapshotCall[] = {
    0xE8, 0xCC, 0x87, 0x23, 0x00
};
constexpr std::uint8_t kExpectedSetSoundControlFlagPrologue[] = {
    0xA0, 0xBC, 0xE5, 0x8E, 0x00
};
constexpr std::uint8_t kExpectedScriptSpawnCopPrologue[] = {
    0x83, 0xEC, 0x18, 0x57, 0x8B, 0x7C, 0x24, 0x20
};

#if defined(__GNUC__)
#define CPA_CDECL __attribute__((cdecl))
#define CPA_THISCALL __attribute__((thiscall))
#else
#define CPA_CDECL __cdecl
#define CPA_THISCALL __thiscall
#endif

struct Vector3 {
    float x;
    float y;
    float z;
};

struct KeyBinding {
    int source;
    int original;
    std::uint8_t* instruction;
};

using SetCopGoalFn = void(CPA_THISCALL*)(void*, void*, void*);
using TargetFn = void(CPA_THISCALL*)(void*, void*);
using ClearTargetFn = void(CPA_THISCALL*)(void*);
using GetInterfaceHandleFn = void*(CPA_CDECL*)();
using FindInterfaceFn = void*(CPA_THISCALL*)(void*, void*);
using GetGameElementFn = void*(CPA_CDECL*)(int);
using HudTickFn = void(CPA_THISCALL*)(void*, std::uint32_t, std::uint32_t);
using BuildVehicleAudioSnapshotFn =
    bool(CPA_THISCALL*)(
        game::ActiveVehicleAudioComponent*,
        game::VehicleAudioSnapshot*);
using CarSfxBindFn = void(CPA_THISCALL*)(void*, void*);
using CreateCarSfxSirenFn = void*(CPA_CDECL*)(int);
using InitializeCarSfxContainerFn =
    void(CPA_THISCALL*)(void*, std::uint32_t);
using AssignDefaultCarSfxMixersFn = void(CPA_THISCALL*)(void*);
using SetSoundControlFlagFn = void(CPA_CDECL*)(int, int, int);
using BarrierFn = void(CPA_THISCALL*)(void*);
using SetUiNodeFromStringFn = void(CPA_CDECL*)(
    void*, const char*);
using GenericMessageFn = void(CPA_THISCALL*)(
    void*, const char*, bool, std::uint32_t, std::uint32_t,
    std::uint32_t, std::uint32_t);
using ScriptSpawnCopFn = void(CPA_CDECL*)(
    void*, const char*, bool, bool);

struct PursuitTargetContext {
    void* simable = nullptr;
    void* vehicle = nullptr;
    void* pursuit = nullptr;
    int raceIndex = -1;
    int assignedCops = 0;
    float distanceToPlayerSquared = 0.0f;
    int nativeCopCount = 0;
    float evadeLevel = 0.0f;
    float timeUntilBusted = 0.0f;
    bool inSight = false;
    bool canShowBusted = false;
};

SetCopGoalFn g_originalSetCopGoal = nullptr;
HudTickFn g_originalHudTick = nullptr;
BuildVehicleAudioSnapshotFn g_originalBuildVehicleAudioSnapshot = nullptr;
CarSfxBindFn g_originalCarSfxSirenBind = nullptr;
InitializeCarSfxContainerFn g_originalInitializeCarSfxContainer = nullptr;
SetSoundControlFlagFn g_originalSetSoundControlFlag = nullptr;
ScriptSpawnCopFn g_originalScriptSpawnCop = nullptr;
void* g_trampoline = nullptr;
void* g_carSfxContainerTrampoline = nullptr;
void* g_setSoundControlFlagTrampoline = nullptr;
void* g_scriptSpawnCopTrampoline = nullptr;
std::uintptr_t g_imageBase = 0;
bool g_enabled = true;
bool g_requirePursuitRaces = true;
bool g_reworkPursuitRacesEnabled = true;
bool g_debugLog = false;
bool g_ignoreTrackBarriers = true;
bool g_policeSirenEnabled = true;
bool g_showTargetInfo = false;
bool g_debugTargetOverlay = true;
bool g_barrierFunctionsSupported = false;
bool g_barriersSuppressed = false;
bool g_abilityPatchesInstalled = false;
bool g_abilityPatchMismatchLogged = false;
bool g_sirenHookHitLogged = false;
bool g_sirenStateAppliedLogged = false;
bool g_sirenConfiguredStateLogged = false;
bool g_sirenAudioComponentLogged = false;
bool g_sirenPlayerBodyLogged = false;
bool g_sirenCopBodyLogged = false;
bool g_sirenAIBodyLogged = false;
bool g_playerAudioStateDumped = false;
bool g_copAudioStateDumped = false;
bool g_sirenControllerStateDumped = false;
bool g_nativeSirenBindLogged = false;
bool g_deferredSirenCreatedLogged = false;
bool g_playerSirenMixerMuted = true;
bool g_carSfxBindHookInstalled = false;
bool g_carSfxContainerHookInstalled = false;
bool g_finalAudioSnapshotHookInstalled = false;
bool g_soundControlFlagHookInstalled = false;
bool g_scriptSpawnCopHookInstalled = false;
volatile LONG g_carSfxSirenBindCount = 0;
volatile LONG g_carSfxContainerRecordIndex = 0;
void* g_recentCarSfxContainers[256]{};
game::CarSfxSiren* g_lastPlayerSirenController = nullptr;
game::CarSfxContainer* g_lastPlayerSirenOwner = nullptr;
game::MixerControls g_playerSirenPrimaryMixer{};
game::MixerControls g_playerSirenActiveMixer{};
DWORD g_nextAbilityPatchAttemptAt = 0;
unsigned g_abilityPatchAttempts = 0;
DWORD g_retargetIntervalMs = kDefaultRetargetIntervalMs;
DWORD g_nextRetargetAt = 0;
int g_sirenOnState = kDefaultSirenOn;
int g_liveSirenState = kDefaultSirenOn;
int g_sirenVolumePercent = 100;
int g_playerSirenBasePitchCents = 0;
int g_playerSirenPitchCents = 0;
void* g_focusRacer = nullptr;
void* g_playerRegisteredPursuit = nullptr;
void* g_registeredPlayerVehicle = nullptr;
PursuitTargetContext g_pursuitTargets[kMaxRaceEntries]{};
int g_pursuitTargetCount = 0;
DWORD g_nextTargetMessageAt = 0;
DWORD g_nextDebugTargetAt = 0;
void* g_lastDebugTarget = nullptr;
int g_lastLoggedCopCount = -1;
int g_lastLoggedTargetCount = -1;
bool g_wasPoliceMode = false;
int g_lastModeGate = -1;

KeyBinding g_abilityKeys[] = {
    {'1', VK_NUMPAD8, nullptr},
    {'2', VK_NUMPAD6, nullptr},
    {'3', VK_NUMPAD2, nullptr},
    {'4', VK_NUMPAD4, nullptr},
};

PursuitTargetContext* FindPursuitTarget(void* simable);

std::uintptr_t Rebase(std::uintptr_t preferredAddress) {
    return g_imageBase +
        (preferredAddress - game::address::PreferredImageBase);
}

bool IsReadable(const void* ptr, std::size_t size = sizeof(void*)) {
    if (!ptr || size == 0) return false;
    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQuery(ptr, &mbi, sizeof(mbi))) return false;
    if (mbi.State != MEM_COMMIT) return false;
    if ((mbi.Protect & PAGE_GUARD) || (mbi.Protect & PAGE_NOACCESS)) return false;
    const auto begin = reinterpret_cast<std::uintptr_t>(ptr);
    const auto end = begin + size;
    const auto regionEnd =
        reinterpret_cast<std::uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
    return end >= begin && end <= regionEnd;
}

bool IsExecutableAddress(const void* address);

void DebugWrite(const char* message) {
    if (!message) return;
    OutputDebugStringA("[CopPlayerAlly] ");
    OutputDebugStringA(message);
    OutputDebugStringA("\n");
    if (!g_debugLog) return;

    HANDLE file = CreateFileA(
        "SCRIPTS\\CopPlayerAlly.log", FILE_APPEND_DATA,
        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    const char prefix[] = "[CopPlayerAlly] ";
    const char newline[] = "\r\n";
    WriteFile(file, prefix, sizeof(prefix) - 1, &written, nullptr);
    WriteFile(file, message, static_cast<DWORD>(std::strlen(message)), &written, nullptr);
    WriteFile(file, newline, sizeof(newline) - 1, &written, nullptr);
    CloseHandle(file);
}

void DebugAudioState(
    const char* owner, const game::VehicleAudioState* state) {
    if (!owner ||
        !IsReadable(state, game::VehicleAudioState::MinimumReadableSize)) {
        return;
    }
    const auto* bytes =
        reinterpret_cast<const std::uint8_t*>(state);
    char line[320]{};
    wsprintfA(
        line,
        "%s audio: ptr=%p type=%ld siren=%ld legacyA0=%ld "
        "flags90=%u 94=%u 95=%u 96=%u 97=%u 6c=%u enabled=%u "
        "words78=%08lX/%08lX/%08lX/%08lX/%08lX/%08lX",
        owner, state, state->Type(), state->SirenMode(),
        game::Field<const LONG>(state, 0xA0u),
        static_cast<unsigned>(bytes[0x90]),
        static_cast<unsigned>(bytes[0x94]),
        static_cast<unsigned>(bytes[0x95]),
        static_cast<unsigned>(bytes[0x96]),
        static_cast<unsigned>(bytes[0x97]),
        static_cast<unsigned>(bytes[0x6C]),
        static_cast<unsigned>(state->Enabled()),
        game::Field<const DWORD>(state, 0x78u),
        game::Field<const DWORD>(state, 0x7Cu),
        game::Field<const DWORD>(state, 0x80u),
        game::Field<const DWORD>(state, 0x84u),
        game::Field<const DWORD>(state, 0x88u),
        game::Field<const DWORD>(state, 0x8Cu));
    DebugWrite(line);
}

void DebugSirenController(
    const char* label, const game::CarSfxSiren* controller,
    const game::CarSfxContainer* owner) {
    if (!label ||
        !IsReadable(controller, game::CarSfxSiren::Size) ||
        !IsReadable(owner, game::CarSfxContainer::MinimumReadableSize)) {
        return;
    }
    char line[320]{};
    wsprintfA(
        line,
        "%s CARSFX_Siren: self=%p owner=%p ownerType=%ld state=%p "
        "linkC=%p link10=%p primary14=%p active18=%p voice28=%p "
        "mode38=%ld",
        label, controller, owner, owner->OwnerType(), owner->State(),
        controller->PrimaryMixer(), controller->ActiveMixer(),
        controller->Owner(), controller->ActiveOwner(),
        controller->Voice(), controller->CachedMode());
    DebugWrite(line);
}

void DebugSirenMixer(
    const game::MixerControls* mixer, const game::AudioVoice* voice) {
    if (!IsReadable(mixer, sizeof(*mixer))) return;
    char line[320]{};
    if (IsReadable(voice, game::AudioVoice::Size)) {
        wsprintfA(
            line,
            "player siren mixer: %08lX/%08lX/%08lX "
            "voice: %08lX/%08lX/%08lX/%08lX/%08lX/%08lX/%08lX/%08lX",
            mixer->PackedGain(), mixer->PackedPitch(),
            mixer->SpatialGain(), voice->Handle(),
            voice->PrimaryGain(), voice->Pitch(),
            voice->SecondaryGain(), voice->SpatialAttenuation(),
            voice->SirenMode(), voice->EventId(),
            game::Field<const DWORD>(voice, 0x1Cu));
    } else {
        wsprintfA(
            line,
            "player siren mixer: %08lX/%08lX/%08lX voice unavailable",
            mixer->PackedGain(), mixer->PackedPitch(),
            mixer->SpatialGain());
    }
    DebugWrite(line);
}

template <typename Fn>
Fn VirtualFunction(void* object, std::size_t slot) {
    if (!IsReadable(object)) return nullptr;
    auto** table = *reinterpret_cast<void***>(object);
    if (!IsReadable(table + slot)) return nullptr;
    return reinterpret_cast<Fn>(table[slot]);
}

void* FindIVehicle(void* simable) {
    if (!IsReadable(simable, 8)) return nullptr;
    void* comObject = *reinterpret_cast<void**>(
        static_cast<std::uint8_t*>(simable) + sizeof(void*));
    if (!IsReadable(comObject)) return nullptr;
    const auto getHandle =
        reinterpret_cast<GetInterfaceHandleFn>(
            Rebase(game::address::global::VehicleInterfaceHandle));
    const auto findInterface =
        reinterpret_cast<FindInterfaceFn>(
            Rebase(game::address::function::FindInterface));
    return findInterface(comObject, getHandle());
}

const Vector3* VehiclePosition(void* vehicle) {
    using Fn = const Vector3*(CPA_THISCALL*)(void*);
    const auto fn = VirtualFunction<Fn>(vehicle, 3);
    return fn ? fn(vehicle) : nullptr;
}

const char* VehicleName(void* vehicle) {
    using Fn = const char*(CPA_THISCALL*)(void*);
    const auto fn = VirtualFunction<Fn>(vehicle, 19);
    return fn ? fn(vehicle) : nullptr;
}

bool VehicleDestroyed(void* vehicle) {
    using Fn = bool(CPA_THISCALL*)(void*);
    const auto fn = VirtualFunction<Fn>(vehicle, 31);
    return !fn || fn(vehicle);
}

bool VehicleActive(void* vehicle) {
    using Fn = bool(CPA_THISCALL*)(void*);
    const auto fn = VirtualFunction<Fn>(vehicle, 34);
    return fn && fn(vehicle);
}

void* VehicleAI(void* vehicle) {
    using Fn = void*(CPA_THISCALL*)(void*);
    const auto fn = VirtualFunction<Fn>(vehicle, game::slot::VehicleAi);
    return fn ? fn(vehicle) : nullptr;
}

void* AiPursuit(void* ai) {
    using Fn = void*(CPA_THISCALL*)(void*);
    const auto fn = VirtualFunction<Fn>(ai, game::slot::AiPursuit);
    return fn ? fn(ai) : nullptr;
}

void* PursuitTarget(void* pursuit) {
    using Fn = void*(CPA_THISCALL*)(void*);
    const auto fn = VirtualFunction<Fn>(pursuit, game::slot::PursuitTarget);
    return fn ? fn(pursuit) : nullptr;
}

int PursuitCopCount(void* pursuit) {
    using Fn = int(CPA_THISCALL*)(void*);
    const auto fn = VirtualFunction<Fn>(pursuit, 3);
    return fn && IsExecutableAddress(reinterpret_cast<void*>(fn))
        ? fn(pursuit)
        : 0;
}

float PursuitEvadeLevel(void* pursuit) {
    using Fn = float(CPA_THISCALL*)(void*);
    const auto fn = VirtualFunction<Fn>(pursuit, 7);
    return fn && IsExecutableAddress(reinterpret_cast<void*>(fn))
        ? fn(pursuit)
        : 0.0f;
}

bool PursuitPerpInSight(void* pursuit) {
    using Fn = bool(CPA_THISCALL*)(void*);
    const auto fn = VirtualFunction<Fn>(pursuit, 10);
    return fn && IsExecutableAddress(reinterpret_cast<void*>(fn)) &&
        fn(pursuit);
}

float PursuitTimeUntilBusted(void* pursuit) {
    using Fn = float(CPA_THISCALL*)(void*);
    const auto fn = VirtualFunction<Fn>(pursuit, 24);
    return fn && IsExecutableAddress(reinterpret_cast<void*>(fn))
        ? fn(pursuit)
        : 0.0f;
}

bool PursuitMeterCanShowBusted(void* pursuit) {
    using Fn = bool(CPA_THISCALL*)(void*);
    const auto fn = VirtualFunction<Fn>(pursuit, 25);
    return fn && IsExecutableAddress(reinterpret_cast<void*>(fn)) &&
        fn(pursuit);
}

bool IsSupportedPursuit(void* pursuit) {
    return IsReadable(pursuit) &&
        *reinterpret_cast<void**>(pursuit) ==
            reinterpret_cast<void*>(
                Rebase(game::address::vtable::AiPursuit));
}

void DetachPlayerFromPursuit() {
    void* pursuit = g_playerRegisteredPursuit;
    void* vehicle = g_registeredPlayerVehicle;
    g_playerRegisteredPursuit = nullptr;
    g_registeredPlayerVehicle = nullptr;
    if (!IsSupportedPursuit(pursuit) || !IsReadable(vehicle)) {
        return;
    }
    using Fn = void(CPA_THISCALL*)(void*, void*);
    const auto removeVehicle =
        VirtualFunction<Fn>(pursuit, 31);
    if (removeVehicle != reinterpret_cast<Fn>(
            Rebase(
                game::address::function::
                    RemovePursuitVehicle))) {
        DebugWrite(
            "IPursuit RemoveVehicle mismatch; stale player link not touched");
        return;
    }
    removeVehicle(pursuit, vehicle);
    DebugWrite("police player detached from AI racer pursuit");
}

void AttachPlayerToFocusedPursuit(void* playerVehicle) {
    auto* target = FindPursuitTarget(g_focusRacer);
    void* pursuit = target ? target->pursuit : nullptr;
    if (pursuit == g_playerRegisteredPursuit &&
        playerVehicle == g_registeredPlayerVehicle) {
        return;
    }
    DetachPlayerFromPursuit();
    if (!IsSupportedPursuit(pursuit) ||
        !IsReadable(playerVehicle)) {
        return;
    }
    using Fn = void(CPA_THISCALL*)(void*, void*);
    const auto addVehicle =
        VirtualFunction<Fn>(pursuit, 30);
    if (addVehicle != reinterpret_cast<Fn>(
            Rebase(
                game::address::function::
                    AddPursuitVehicle))) {
        DebugWrite(
            "IPursuit AddVehicle mismatch; player pursuit link disabled");
        return;
    }
    addVehicle(pursuit, playerVehicle);
    g_playerRegisteredPursuit = pursuit;
    g_registeredPlayerVehicle = playerVehicle;
    DebugWrite("police player attached to focused AI racer pursuit");
}

void* TargetSimable(void* target) {
    if (!IsReadable(
            target,
            game::layout::PursuitTargetSimable + sizeof(void*))) {
        return nullptr;
    }
    return *reinterpret_cast<void**>(
        static_cast<std::uint8_t*>(target) +
        game::layout::PursuitTargetSimable);
}

void Acquire(void* target, void* simable) {
    if (!target || !simable || TargetSimable(target) == simable) return;
    const auto fn = reinterpret_cast<TargetFn>(
        Rebase(game::address::function::AcquirePursuitTarget));
    fn(target, simable);
}

void Clear(void* target) {
    if (!target) return;
    const auto fn = reinterpret_cast<ClearTargetFn>(
        Rebase(game::address::function::ClearPursuitTarget));
    fn(target);
}

bool ContainsCop(const char* value) {
    if (!value) return false;
    for (; value[0] && value[1] && value[2]; ++value) {
        const char a = static_cast<char>(value[0] & ~0x20);
        const char b = static_cast<char>(value[1] & ~0x20);
        const char c = static_cast<char>(value[2] & ~0x20);
        if (a == 'C' && b == 'O' && c == 'P') return true;
    }
    return false;
}

void* PlayerSimable() {
    const auto getPlayer = reinterpret_cast<GetGameElementFn>(
        Rebase(game::address::function::GetPlayerGameElement));
    return getPlayer ? getPlayer(0) : nullptr;
}

void* RacerSimable(int zeroBasedIndex) {
    const auto getRacer = reinterpret_cast<GetGameElementFn>(
        Rebase(game::address::function::GetRacerGameElement));
    // Game_GetRacerElement uses one-based racer indices.
    return getRacer ? getRacer(zeroBasedIndex + 1) : nullptr;
}

std::uint8_t* RaceStatus() {
    auto** slot = reinterpret_cast<void**>(
        Rebase(game::address::global::RaceStatus));
    if (!IsReadable(slot)) return nullptr;
    auto* status = static_cast<std::uint8_t*>(*slot);
    return IsReadable(
               status, game::layout::RaceActivelyRacing + 1)
        ? status
        : nullptr;
}

bool RaceIsActive() {
    auto* status = RaceStatus();
    if (!status) return false;
    return *reinterpret_cast<int*>(
               status + game::layout::RacePlayMode) ==
               kPlayModeRacing &&
           status[game::layout::RaceActivelyRacing] != 0;
}

void SuppressTrackBarriers() {
    if (!g_ignoreTrackBarriers || !g_barrierFunctionsSupported ||
        g_barriersSuppressed) {
        return;
    }
    void* status = RaceStatus();
    if (!status) return;
    const auto disable = reinterpret_cast<BarrierFn>(
        Rebase(game::address::function::DisableTrackBarriers));
    disable(status);
    g_barriersSuppressed = true;
    DebugWrite("race barriers disabled for police-player mode");
}

void RestoreTrackBarriers() {
    if (!g_barriersSuppressed) return;
    void* status = RaceStatus();
    if (status && g_barrierFunctionsSupported) {
        const auto enable = reinterpret_cast<BarrierFn>(
            Rebase(game::address::function::EnableTrackBarriers));
        enable(status);
        DebugWrite("race barriers restored");
    }
    g_barriersSuppressed = false;
}

bool PolicePlayerMode(void** playerVehicleOut, void** playerSimableOut) {
    int gate = 0;
    if (!g_enabled) gate = 1;
    else if (!RaceIsActive()) gate = 2;
    else if (g_requirePursuitRaces && !g_reworkPursuitRacesEnabled) gate = 3;

    void* playerSimable = gate ? nullptr : PlayerSimable();
    if (!gate && !playerSimable) gate = 4;
    void* playerVehicle =
        playerSimable ? FindIVehicle(playerSimable) : nullptr;
    if (!gate && !playerVehicle) gate = 5;
    if (!gate && !ContainsCop(VehicleName(playerVehicle))) gate = 6;

    if (gate != g_lastModeGate && g_debugLog) {
        switch (gate) {
            case 0: DebugWrite("mode check: active COP player found"); break;
            case 1: DebugWrite("mode check: plugin disabled"); break;
            case 2: DebugWrite("mode check: race is not active"); break;
            case 3: DebugWrite("mode check: Rework pursuit races disabled"); break;
            case 4: DebugWrite("mode check: player simable unavailable"); break;
            case 5: DebugWrite("mode check: player IVehicle unavailable"); break;
            case 6: DebugWrite("mode check: player vehicle name is not COP*"); break;
        }
        g_lastModeGate = gate;
    }
    if (gate) return false;
    if (playerVehicleOut) *playerVehicleOut = playerVehicle;
    if (playerSimableOut) *playerSimableOut = playerSimable;
    return true;
}

bool RacerInfoAllowsTarget(void* simable) {
    auto* status = RaceStatus();
    if (!status) return false;
    int count = *reinterpret_cast<int*>(
        status + game::layout::RaceCount);
    if (count < 0) return false;
    if (count > kMaxRaceEntries) count = kMaxRaceEntries;
    for (int i = 0; i < count; ++i) {
        auto* info =
            status + game::layout::RaceInfo +
            i * game::layout::RaceInfoStride;
        if (RacerSimable(i) != simable) continue;
        const bool eliminated =
            info[28] || info[29] || info[30] || info[31] ||
            info[32] || info[33] || info[400];
        return !eliminated;
    }
    return false;
}

bool IsUsableRacer(void* wantedSimable) {
    if (!wantedSimable || !RacerInfoAllowsTarget(wantedSimable)) return false;
    void* vehicle = FindIVehicle(wantedSimable);
    return vehicle && VehicleActive(vehicle) && !VehicleDestroyed(vehicle);
}

float DistanceSquared(const Vector3& a, const Vector3& b) {
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    const float dz = a.z - b.z;
    return dx * dx + dy * dy + dz * dz;
}

PursuitTargetContext* FindPursuitTarget(void* simable) {
    if (!simable) return nullptr;
    for (int i = 0; i < g_pursuitTargetCount; ++i) {
        if (g_pursuitTargets[i].simable == simable) {
            return &g_pursuitTargets[i];
        }
    }
    return nullptr;
}

void RefreshPursuitTargets(
    void* playerVehicle, void* playerSimable) {
    PursuitTargetContext refreshed[kMaxRaceEntries]{};
    int refreshedCount = 0;
    auto* status = RaceStatus();
    if (!status) {
        g_pursuitTargetCount = 0;
        g_focusRacer = nullptr;
        return;
    }
    const Vector3* playerPosition = VehiclePosition(playerVehicle);
    int count = *reinterpret_cast<int*>(
        status + game::layout::RaceCount);
    if (count < 0) count = 0;
    if (count > kMaxRaceEntries) count = kMaxRaceEntries;
    for (int i = 0; i < count; ++i) {
        void* simable = RacerSimable(i);
        if (!simable || simable == playerSimable) continue;
        void* vehicle = FindIVehicle(simable);
        if (!vehicle || !VehicleActive(vehicle) || VehicleDestroyed(vehicle) ||
            !RacerInfoAllowsTarget(simable)) {
            continue;
        }
        auto& target = refreshed[refreshedCount++];
        target.simable = simable;
        target.vehicle = vehicle;
        target.raceIndex = i;
        void* ai = VehicleAI(vehicle);
        target.pursuit = ai ? AiPursuit(ai) : nullptr;
        const Vector3* position = VehiclePosition(vehicle);
        if (playerPosition && position) {
            target.distanceToPlayerSquared =
                DistanceSquared(*playerPosition, *position);
        }
    }

    for (int i = 0; i < kMaxRaceEntries; ++i) {
        g_pursuitTargets[i] =
            i < refreshedCount
                ? refreshed[i]
                : PursuitTargetContext{};
    }
    g_pursuitTargetCount = refreshedCount;

    if (!FindPursuitTarget(g_focusRacer)) {
        if (g_focusRacer) {
            DebugWrite(
                "focus racer left the pursuit; selecting another");
        }
        g_focusRacer = nullptr;
        float nearest = 3.402823466e+38F;
        for (int i = 0; i < g_pursuitTargetCount; ++i) {
            if (g_pursuitTargets[i].distanceToPlayerSquared < nearest) {
                nearest =
                    g_pursuitTargets[i].distanceToPlayerSquared;
                g_focusRacer = g_pursuitTargets[i].simable;
            }
        }
        if (g_focusRacer) {
            DebugWrite(
                "selected stable AI racer as HUD pursuit focus");
        }
    }
}

void* SelectStableRacer(void* playerVehicle) {
    if (FindPursuitTarget(g_focusRacer)) return g_focusRacer;
    RefreshPursuitTargets(playerVehicle, PlayerSimable());
    return g_focusRacer;
}

game::ActiveVehicleAudioComponent** ActiveVehicleComponents(
    int* countOut) {
    if (countOut) *countOut = 0;
    auto* listSlot = reinterpret_cast<std::uintptr_t*>(
        Rebase(
            game::address::global::ActiveVehicleAudioComponents));
    auto* countSlot = reinterpret_cast<int*>(
        Rebase(
            game::address::global::ActiveVehicleAudioComponentCount));
    if (!IsReadable(listSlot) || !IsReadable(countSlot)) return nullptr;
    const int count = *countSlot;
    auto** components =
        reinterpret_cast<game::ActiveVehicleAudioComponent**>(*listSlot);
    if (!components || count <= 0 ||
        count > kMaxActiveVehicleComponents ||
        !IsReadable(
            components,
            static_cast<std::size_t>(count) * sizeof(void*))) {
        return nullptr;
    }
    if (countOut) *countOut = count;
    return components;
}

void* AiPersonalTarget(void* ai) {
    using Fn = void*(CPA_THISCALL*)(void*);
    const auto getTarget =
        VirtualFunction<Fn>(ai, game::slot::LegacyGetTarget);
    return getTarget ? getTarget(ai) : nullptr;
}

void* AiVehicleObject(void* ai) {
    using Fn = void*(CPA_THISCALL*)(void*);
    const auto getVehicle =
        VirtualFunction<Fn>(ai, game::slot::AiVehicle);
    return getVehicle ? getVehicle(ai) : nullptr;
}

bool IsPoliceAi(void* ai) {
    if (!IsReadable(ai)) return false;
    const void* table = *reinterpret_cast<void**>(ai);
    return table == reinterpret_cast<void*>(
                        Rebase(game::address::vtable::AiCopCar)) ||
           table == reinterpret_cast<void*>(
                        Rebase(game::address::vtable::AiHelicopter));
}

bool IsPoliceVehicle(void* vehicle, void* ai) {
    return ai &&
        (IsPoliceAi(ai) || ContainsCop(VehicleName(vehicle)));
}

PursuitTargetContext* SelectBalancedTarget(void* copVehicle) {
    const Vector3* copPosition = VehiclePosition(copVehicle);
    PursuitTargetContext* best = nullptr;
    float bestDistance = 3.402823466e+38F;
    for (int i = 0; i < g_pursuitTargetCount; ++i) {
        auto& target = g_pursuitTargets[i];
        const Vector3* targetPosition = VehiclePosition(target.vehicle);
        const float distance =
            copPosition && targetPosition
                ? DistanceSquared(*copPosition, *targetPosition)
                : target.distanceToPlayerSquared;
        if (!best ||
            target.assignedCops < best->assignedCops ||
            (target.assignedCops == best->assignedCops &&
             distance < bestDistance)) {
            best = &target;
            bestDistance = distance;
        }
    }
    return best;
}

void AssignCopGoal(void* ai, PursuitTargetContext* target) {
    if (!ai || !target || !g_originalSetCopGoal) return;
    ++target->assignedCops;
    auto* goal = static_cast<std::uint8_t*>(ai) +
        game::layout::CopGoalVehicleDelta;
    g_originalSetCopGoal(goal, nullptr, target->simable);
}

void RefreshNativePursuitState() {
    for (int i = 0; i < g_pursuitTargetCount; ++i) {
        auto& target = g_pursuitTargets[i];
        if (!target.pursuit) continue;
        const int nativeCopCount =
            PursuitCopCount(target.pursuit);
        target.nativeCopCount =
            nativeCopCount >= 0 &&
                    nativeCopCount <= kMaxActiveVehicleComponents
                ? nativeCopCount
                : 0;
        const float evade =
            PursuitEvadeLevel(target.pursuit);
        target.evadeLevel =
            std::isfinite(evade) && evade >= 0.0f
                ? (evade > 1.0f ? 1.0f : evade)
                : 0.0f;
        const float busted =
            PursuitTimeUntilBusted(target.pursuit);
        target.timeUntilBusted =
            std::isfinite(busted) && busted >= 0.0f &&
                    busted < 600.0f
                ? busted
                : 0.0f;
        target.inSight =
            PursuitPerpInSight(target.pursuit);
        target.canShowBusted =
            PursuitMeterCanShowBusted(target.pursuit);
    }
}

void RepairCopTargets(void* playerSimable) {
    for (int i = 0; i < g_pursuitTargetCount; ++i) {
        g_pursuitTargets[i].assignedCops = 0;
    }

    int componentCount = 0;
    auto** components = ActiveVehicleComponents(&componentCount);
    if (!components) return;

    // Count valid native assignments first. This makes new/incorrect cops
    // choose the least-covered racer instead of all selecting racer zero.
    for (int i = 0; i < componentCount; ++i) {
        auto* component = components[i];
        if (!IsReadable(
                component,
                game::ActiveVehicleAudioComponent::MinimumReadableSize)) {
            continue;
        }
        auto* body = component->Vehicle();
        if (!IsReadable(body, game::PhysicsVehicle::MinimumReadableSize)) {
            continue;
        }
        void* simable = body->Simable();
        void* vehicle = FindIVehicle(simable);
        void* ai = vehicle ? VehicleAI(vehicle) : nullptr;
        if (!IsPoliceVehicle(vehicle, ai)) continue;
        void* assignedSimable = TargetSimable(AiPersonalTarget(ai));
        auto* assigned = FindPursuitTarget(assignedSimable);
        if (assigned) ++assigned->assignedCops;
    }

    int policeCount = 0;
    for (int i = 0; i < componentCount; ++i) {
        auto* component = components[i];
        if (!IsReadable(
                component,
                game::ActiveVehicleAudioComponent::MinimumReadableSize)) {
            continue;
        }
        auto* body = component->Vehicle();
        if (!IsReadable(body, game::PhysicsVehicle::MinimumReadableSize)) {
            continue;
        }
        void* simable = body->Simable();
        void* vehicle = FindIVehicle(simable);
        void* ai = vehicle ? VehicleAI(vehicle) : nullptr;
        if (!IsPoliceVehicle(vehicle, ai)) continue;
        ++policeCount;

        void* personalTarget = AiPersonalTarget(ai);
        void* assignedSimable = TargetSimable(personalTarget);
        if (!assignedSimable) {
            // A genuinely idle patrol remains idle. In particular it must
            // not light up just because the police player is nearby.
            continue;
        }
        if (FindPursuitTarget(assignedSimable)) continue;
        if (assignedSimable != playerSimable &&
            IsUsableRacer(assignedSimable)) {
            continue;
        }

        auto* replacement = SelectBalancedTarget(vehicle);
        if (replacement) {
            AssignCopGoal(ai, replacement);
        } else {
            Clear(personalTarget);
        }
    }

    if (g_debugLog &&
        (policeCount != g_lastLoggedCopCount ||
         g_pursuitTargetCount != g_lastLoggedTargetCount)) {
        char line[160]{};
        wsprintfA(
            line,
            "pursuit registry: racers=%ld police=%ld",
            g_pursuitTargetCount, policeCount);
        DebugWrite(line);
        g_lastLoggedCopCount = policeCount;
        g_lastLoggedTargetCount = g_pursuitTargetCount;
    }
    RefreshNativePursuitState();
}

void RetargetAllCops(
    void* playerVehicle, void* playerSimable, void* racer) {
    void* playerAi = VehicleAI(playerVehicle);
    void* pursuit = playerAi ? AiPursuit(playerAi) : nullptr;
    void* globalTarget = pursuit ? PursuitTarget(pursuit) : nullptr;
    if (racer) {
        Acquire(globalTarget, racer);
    } else if (TargetSimable(globalTarget) == playerSimable) {
        Clear(globalTarget);
    }
    RepairCopTargets(playerSimable);
}

bool IsExecutableProtection(DWORD protection) {
    const DWORD value = protection & 0xFFu;
    return value == PAGE_EXECUTE ||
           value == PAGE_EXECUTE_READ ||
           value == PAGE_EXECUTE_READWRITE ||
           value == PAGE_EXECUTE_WRITECOPY;
}

bool IsExecutableAddress(const void* address) {
    MEMORY_BASIC_INFORMATION mbi{};
    return address &&
           VirtualQuery(address, &mbi, sizeof(mbi)) &&
           mbi.State == MEM_COMMIT &&
           IsExecutableProtection(mbi.Protect);
}

std::size_t MainImageSize() {
    auto* image = reinterpret_cast<std::uint8_t*>(g_imageBase);
    if (!IsReadable(image, sizeof(IMAGE_DOS_HEADER))) return 0;
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0) return 0;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(
        image + dos->e_lfanew);
    if (!IsReadable(nt, sizeof(*nt)) ||
        nt->Signature != IMAGE_NT_SIGNATURE) {
        return 0;
    }
    return nt->OptionalHeader.SizeOfImage;
}

bool IsExternalExecutableHook(const void* address) {
    if (!IsExecutableAddress(address)) return false;
    const std::size_t imageSize = MainImageSize();
    const auto value = reinterpret_cast<std::uintptr_t>(address);
    return imageSize &&
           (value < g_imageBase || value >= g_imageBase + imageSize);
}

std::uint8_t* FindAbilityKeyInstruction(
    std::uint8_t* imageBase,
    std::size_t imageSize,
    std::uint8_t originalKey,
    std::uint8_t configuredKey) {
    const std::uint8_t suffix[] = {0xFF, 0xD6, 0x66, 0x85, 0xC0};
    std::uint8_t* found = nullptr;
    auto* cursor = imageBase;
    auto* imageEnd = imageBase + imageSize;

    while (cursor < imageEnd) {
        MEMORY_BASIC_INFORMATION mbi{};
        if (!VirtualQuery(cursor, &mbi, sizeof(mbi))) break;
        auto* regionBegin = static_cast<std::uint8_t*>(mbi.BaseAddress);
        auto* regionEnd = regionBegin + mbi.RegionSize;
        if (regionEnd > imageEnd) regionEnd = imageEnd;
        if (regionBegin < imageBase) regionBegin = imageBase;

        if (mbi.State == MEM_COMMIT &&
            !(mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) &&
            IsExecutableProtection(mbi.Protect)) {
            for (auto* p = regionBegin; p + 7 <= regionEnd; ++p) {
                if (p[0] != 0x6A ||
                    (p[1] != originalKey && p[1] != configuredKey) ||
                    std::memcmp(p + 2, suffix, sizeof(suffix)) != 0) {
                    continue;
                }
                // Ambiguous signatures are rejected instead of patching an
                // unrelated GetAsyncKeyState call.
                if (found && found != p) return nullptr;
                found = p;
            }
        }
        if (regionEnd <= cursor) break;
        cursor = regionEnd;
    }
    return found;
}

void InstallAbilityKeyPatches() {
    if (g_abilityPatchesInstalled || g_abilityPatchAttempts >= 10) return;
    const DWORD now = GetTickCount();
    if (static_cast<LONG>(g_nextAbilityPatchAttemptAt - now) > 0) return;
    g_nextAbilityPatchAttemptAt = now + 1000;
    ++g_abilityPatchAttempts;

    auto* reworkBase = reinterpret_cast<std::uint8_t*>(
        GetModuleHandleA("ReworkExtras.asi"));
    if (!reworkBase || !IsReadable(reworkBase, sizeof(IMAGE_DOS_HEADER))) return;
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(reworkBase);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE ||
        dos->e_lfanew <= 0 ||
        !IsReadable(
            reworkBase + dos->e_lfanew, sizeof(IMAGE_NT_HEADERS32))) {
        return;
    }
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(
        reworkBase + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return;
    const std::size_t imageSize = nt->OptionalHeader.SizeOfImage;

    for (auto& binding : g_abilityKeys) {
        binding.instruction = FindAbilityKeyInstruction(
            reworkBase, imageSize,
            static_cast<std::uint8_t>(binding.original),
            static_cast<std::uint8_t>(binding.source));
        if (!binding.instruction) {
            if (!g_abilityPatchMismatchLogged) {
                DebugWrite(
                    "Rework Extras ability keys not unpacked yet; retrying scan");
                g_abilityPatchMismatchLogged = true;
            }
            return;
        }
    }

    for (const auto& binding : g_abilityKeys) {
        auto* instruction = binding.instruction;
        DWORD oldProtect = 0;
        if (!VirtualProtect(
                instruction, 2, PAGE_EXECUTE_READWRITE, &oldProtect)) {
            return;
        }
        instruction[1] = static_cast<std::uint8_t>(binding.source);
        DWORD ignored = 0;
        VirtualProtect(instruction, 2, oldProtect, &ignored);
        FlushInstructionCache(GetCurrentProcess(), instruction, 2);
    }
    g_abilityPatchesInstalled = true;
    DebugWrite("Rework Extras police ability keys patched from INI");
}

void UpdateController() {
    void* playerVehicle = nullptr;
    void* playerSimable = nullptr;
    const bool policeMode =
        PolicePlayerMode(&playerVehicle, &playerSimable);
    if (!policeMode) {
        if (g_wasPoliceMode) {
            DetachPlayerFromPursuit();
            RestoreTrackBarriers();
            g_focusRacer = nullptr;
            g_sirenControllerStateDumped = false;
            DebugWrite("police-player mode ended");
        }
        g_wasPoliceMode = false;
        return;
    }
    if (!g_wasPoliceMode) {
        g_nextRetargetAt = 0;
        g_nextTargetMessageAt = 0;
        g_nextDebugTargetAt = 0;
        g_lastDebugTarget = nullptr;
        SuppressTrackBarriers();
        DebugWrite("police-player mode active");
    }
    g_wasPoliceMode = true;

    const DWORD now = GetTickCount();
    if (static_cast<LONG>(g_nextRetargetAt - now) > 0) return;
    g_nextRetargetAt = now + g_retargetIntervalMs;
    RefreshPursuitTargets(playerVehicle, playerSimable);
    void* racer = SelectStableRacer(playerVehicle);
    RetargetAllCops(playerVehicle, playerSimable, racer);
    AttachPlayerToFocusedPursuit(playerVehicle);
    // AddVehicle changes the target's native contingent immediately.
    RefreshNativePursuitState();
}

void* HudWidget(void* hud, std::size_t offset) {
    if (!IsReadable(hud, game::layout::HudWidgetPointerExtent)) {
        return nullptr;
    }
    void* widget = game::Field<void*>(hud, offset);
    return IsReadable(widget) ? widget : nullptr;
}

void HidePlayerRelativePursuitMeter(void* hud) {
    void* meter = HudWidget(hud, game::layout::HudBustedMeter);
    if (!IsReadable(meter, 0x52u) ||
        *reinterpret_cast<void**>(meter) !=
            reinterpret_cast<void*>(
                Rebase(game::address::vtable::BustedMeter))) {
        return;
    }
    auto* meterInterface =
        static_cast<std::uint8_t*>(meter) +
        game::layout::HudInterface;
    if (*reinterpret_cast<void**>(meterInterface) !=
        reinterpret_cast<void*>(
            Rebase(
                game::address::vtable::BustedMeterInterface))) {
        return;
    }

    // This passive widget is fed by the stock local-player pursuit writer.
    // In police-player mode that source is semantically wrong. Neutralize
    // it; focused-target status is displayed through GenericMessage below.
    game::Field<std::uint8_t>(meter, 0x38u) = 0;
    game::Field<std::uint32_t>(meter, 0x3Cu) = 0;
    game::Field<std::uint8_t>(meter, 0x40u) = 0;
    game::Field<std::uint8_t>(meter, 0x50u) = 0;
    game::Field<std::uint8_t>(meter, 0x51u) = 0;
}

void ShowFocusedTargetInfo(void* hud) {
    if (!g_showTargetInfo) return;
    auto* target = FindPursuitTarget(g_focusRacer);
    if (!target) return;
    const DWORD now = GetTickCount();
    if (static_cast<LONG>(g_nextTargetMessageAt - now) > 0) return;
    g_nextTargetMessageAt = now + kTargetMessageRefreshMs;

    void* widget =
        HudWidget(hud, game::layout::HudLeaderBoard);
    const std::size_t requiredSize =
        game::layout::LeaderBoardTextNodes +
        game::layout::LeaderBoardRowCount * sizeof(void*);
    if (!IsReadable(widget, requiredSize) ||
        *reinterpret_cast<void**>(widget) !=
            reinterpret_cast<void*>(
                Rebase(game::address::vtable::LeaderBoard))) {
        return;
    }

    const char* vehicleName = VehicleName(target->vehicle);
    if (!vehicleName || !*vehicleName) vehicleName = "RACER";
    const int unitCount =
        target->nativeCopCount > 0
            ? target->nativeCopCount
            : target->assignedCops;
    const int evadePercent = static_cast<int>(
        target->evadeLevel * 100.0f + 0.5f);
    char text[48]{};
    if (target->canShowBusted) {
        const int bustedTenths = static_cast<int>(
            target->timeUntilBusted * 10.0f + 0.5f);
        wsprintfA(
            text, "> %.16s  BUST %ld.%ld",
            vehicleName, bustedTenths / 10,
            bustedTenths % 10);
    } else if (unitCount <= 0) {
        wsprintfA(
            text, "> %.22s  NO AI UNITS", vehicleName);
    } else if (evadePercent > 0) {
        wsprintfA(
            text, "> %.14s  EVADE %ld%% C%ld",
            vehicleName, evadePercent, unitCount);
    } else {
        wsprintfA(
            text, "> %.17s  %s C%ld",
            vehicleName,
            target->inSight ? "CHASE" : "SEARCH",
            unitCount);
    }

    int row = target->raceIndex;
    if (row < 0 ||
        row >= static_cast<int>(
            game::layout::LeaderBoardRowCount)) {
        row = 0;
    }
    void* textNode = game::Field<void*>(
        widget,
        game::layout::LeaderBoardTextNodes +
            static_cast<std::size_t>(row) * sizeof(void*));
    if (!IsReadable(textNode)) {
        return;
    }
    const auto setText =
        reinterpret_cast<SetUiNodeFromStringFn>(
            Rebase(
                game::address::function::SetUiNodeFromString));
    setText(textNode, text);
}

void ShowDebugTarget(void* hud) {
    auto* target = FindPursuitTarget(g_focusRacer);
    if (!target) {
        g_lastDebugTarget = nullptr;
        return;
    }
    const char* vehicleName = VehicleName(target->vehicle);
    if (!vehicleName || !*vehicleName) vehicleName = "RACER";

    if (target->simable != g_lastDebugTarget) {
        char line[224]{};
        wsprintfA(
            line,
            "target: raceIndex=%ld car=%.32s simable=%p pursuit=%p "
            "assignedCops=%ld nativeCops=%ld evade=%ld%% sight=%ld",
            target->raceIndex + 1, vehicleName,
            target->simable, target->pursuit,
            target->assignedCops, target->nativeCopCount,
            static_cast<int>(target->evadeLevel * 100.0f + 0.5f),
            target->inSight ? 1 : 0);
        DebugWrite(line);
        g_lastDebugTarget = target->simable;
        g_nextDebugTargetAt = 0;
    }
    if (!g_debugTargetOverlay) return;

    const DWORD now = GetTickCount();
    if (static_cast<LONG>(g_nextDebugTargetAt - now) > 0) return;
    g_nextDebugTargetAt = now + kDebugTargetRefreshMs;

    void* widget =
        HudWidget(hud, game::layout::HudGenericMessage);
    if (!IsReadable(widget, game::layout::HudInterface + sizeof(void*)) ||
        *reinterpret_cast<void**>(widget) !=
            reinterpret_cast<void*>(
                Rebase(game::address::vtable::GenericMessage))) {
        return;
    }
    auto* messageInterface =
        static_cast<std::uint8_t*>(widget) +
        game::layout::HudInterface;
    if (*reinterpret_cast<void**>(messageInterface) !=
        reinterpret_cast<void*>(
            Rebase(
                game::address::vtable::GenericMessageInterface))) {
        return;
    }
    auto** table = *reinterpret_cast<void***>(messageInterface);
    if (!IsReadable(table + 1) ||
        table[1] != reinterpret_cast<void*>(
                        Rebase(
                            game::address::function::
                                GenericMessageRequest))) {
        return;
    }

    char text[48]{};
    wsprintfA(
        text, "TARGET %ld: %.24s",
        target->raceIndex + 1, vehicleName);
    const auto request =
        reinterpret_cast<GenericMessageFn>(table[1]);
    request(
        messageInterface, text, false, 0x8AB83EDBu,
        0u, 0u, 0u);
}

void ApplyPursuitHud(void* hud) {
    if (!PolicePlayerMode(nullptr, nullptr)) return;
    HidePlayerRelativePursuitMeter(hud);
    ShowFocusedTargetInfo(hud);
    ShowDebugTarget(hud);
}

bool IsCarSfxSiren(const game::CarSfxComponent* component) {
    return IsReadable(component) &&
        *reinterpret_cast<void* const*>(component) ==
            reinterpret_cast<void*>(
                Rebase(game::address::vtable::CarSfxSiren));
}

game::CarSfxContainer* FindPlayerCarSfxContainer(
    game::VehicleAudioState* audioState) {
    if (!audioState) return nullptr;
    for (void* candidate : g_recentCarSfxContainers) {
        auto* container =
            static_cast<game::CarSfxContainer*>(candidate);
        if (IsReadable(
                container,
                game::CarSfxContainer::MinimumReadableSize) &&
            container->State() == audioState) {
            return container;
        }
    }
    return nullptr;
}

std::uint32_t BuildCarSfxComponentKey(
    int ownerType, int channel, int componentBit) {
    std::uint32_t key =
        (static_cast<std::uint32_t>(ownerType) << 5) |
        static_cast<std::uint32_t>(channel);
    key =
        (key << 7) | static_cast<std::uint32_t>(componentBit);
    return key << 4;
}

bool EnsurePlayerSiren(
    game::CarSfxContainer* owner,
    game::VehicleAudioState* audioState) {
    if (!IsReadable(
            owner, game::CarSfxContainer::MinimumReadableSize) ||
        owner->State() != audioState) {
        return false;
    }

    auto* cursor = owner->ActiveComponents();
    game::CarSfxComponent* tail = nullptr;
    for (int i = 0; cursor && i < 64; ++i) {
        if (!IsReadable(cursor, sizeof(void*) * 2)) return false;
        if (IsCarSfxSiren(cursor)) {
            g_lastPlayerSirenController =
                static_cast<game::CarSfxSiren*>(cursor);
            g_lastPlayerSirenOwner = owner;
            return true;
        }
        tail = cursor;
        cursor =
            static_cast<game::CarSfxComponent*>(cursor->Next());
    }
    if (cursor) return false;

    auto* context = owner->Context();
    if (!IsReadable(context, 0x10u)) return false;
    const auto createSiren = reinterpret_cast<CreateCarSfxSirenFn>(
        Rebase(game::address::function::CreateCarSfxSiren));
    auto* siren =
        static_cast<game::CarSfxSiren*>(createSiren(0));
    if (!IsReadable(siren, game::CarSfxSiren::Size) ||
        !IsCarSfxSiren(siren)) {
        return false;
    }

    siren->Key() = BuildCarSfxComponentKey(
        context->OwnerType(), owner->Channel(),
        game::CarSfxSiren::ComponentBit);
    using BindFn = void(CPA_THISCALL*)(void*, void*);
    const auto bind =
        VirtualFunction<BindFn>(siren, game::slot::CarSfxBind);
    using InitializeFn = void(CPA_THISCALL*)(void*);
    const auto initialize = VirtualFunction<InitializeFn>(siren, 7);
    if (!bind || !initialize) return false;
    bind(siren, owner);

    siren->Next() = nullptr;
    if (tail) {
        tail->Next() = siren;
    } else {
        owner->ActiveComponents() = siren;
    }
    ++owner->ActiveComponentCount();

    // The normal player mask has no siren route, but the game provides a
    // safe fallback pass for components without explicit mixers. It assigns
    // the same global controls used by native CARSFX and marks them dirty so
    // pause/menu/master-volume changes continue to propagate.
    const auto assignDefaultMixers =
        reinterpret_cast<AssignDefaultCarSfxMixersFn>(
            Rebase(
                game::address::function::
                    AssignDefaultCarSfxMixers));
    assignDefaultMixers(owner);
    if (!IsReadable(
            siren->PrimaryMixer(),
            sizeof(g_playerSirenPrimaryMixer)) ||
        !IsReadable(
            siren->ActiveMixer(),
            sizeof(g_playerSirenActiveMixer))) {
        return false;
    }
    std::memcpy(
        &g_playerSirenPrimaryMixer, siren->PrimaryMixer(),
        sizeof(g_playerSirenPrimaryMixer));
    std::memcpy(
        &g_playerSirenActiveMixer, siren->ActiveMixer(),
        sizeof(g_playerSirenActiveMixer));
    g_playerSirenBasePitchCents =
        g_playerSirenActiveMixer.PitchCents();
    g_playerSirenPitchCents =
        g_playerSirenBasePitchCents;
    g_playerSirenActiveMixer.SetVolumePercent(
        g_sirenVolumePercent);
    g_playerSirenMixerMuted = false;
    siren->PrimaryMixer() = &g_playerSirenPrimaryMixer;
    siren->ActiveMixer() = &g_playerSirenActiveMixer;
    initialize(siren);

    g_lastPlayerSirenController = siren;
    g_lastPlayerSirenOwner = owner;
    if (!g_deferredSirenCreatedLogged) {
        DebugWrite(
            "player CARSFX_Siren created with native fallback mixers");
        g_deferredSirenCreatedLogged = true;
    }
    return true;
}

bool IsGameAudioPaused() {
    const auto* soundControlFlags =
        reinterpret_cast<const std::uint32_t*>(
            Rebase(game::address::global::SoundControlFlags));
    if (!IsReadable(soundControlFlags, sizeof(*soundControlFlags))) {
        return false;
    }

    // AudioManager::Paused also becomes true for non-menu audio modes,
    // including Speedbreaker. The dedicated sound-control bit is the
    // authoritative pause-menu state; the setter hook below applies its
    // transition even when regular HUD/audio ticks have already stopped.
    return (*soundControlFlags &
            game::sound_control_flag::PauseMenu) != 0;
}

void SubmitPlayerSirenMixer() {
    auto* siren = g_lastPlayerSirenController;
    if (!IsReadable(siren, game::CarSfxSiren::Size) ||
        !IsCarSfxSiren(siren) ||
        siren->ActiveMixer() != &g_playerSirenActiveMixer) {
        return;
    }

    // During pause the normal CARSFX frame pass is suspended. Submit one
    // update to the already existing voice so the gain transition is applied
    // immediately. Voice() remains intact, so this cannot create a duplicate.
    using UpdateSoundFn = void(CPA_THISCALL*)(void*);
    const auto updateSound =
        VirtualFunction<UpdateSoundFn>(siren, 10);
    if (updateSound) updateSound(siren);
}

void SetPlayerSirenMixerMuted(bool shouldMute) {
    if (shouldMute == g_playerSirenMixerMuted) return;

    if (shouldMute) {
        g_playerSirenActiveMixer.SetMuted();
    } else {
        g_playerSirenActiveMixer.SetVolumePercent(
            g_sirenVolumePercent);
    }
    g_playerSirenMixerMuted = shouldMute;
    SubmitPlayerSirenMixer();
}

float PlayerSirenTimeScale() {
    auto** clockSlot =
        reinterpret_cast<game::SimulationClock**>(
            Rebase(game::address::global::SimulationClock));
    if (!IsReadable(clockSlot) || !*clockSlot ||
        !IsReadable(
            *clockSlot,
            game::SimulationClock::MinimumReadableSize)) {
        return 1.0f;
    }

    float timeScale = (*clockSlot)->TimeScale();
    if (!std::isfinite(timeScale) || timeScale <= 0.0f) {
        return 1.0f;
    }
    if (timeScale < kMinimumSirenTimeScale) {
        timeScale = kMinimumSirenTimeScale;
    } else if (timeScale > kMaximumSirenTimeScale) {
        timeScale = kMaximumSirenTimeScale;
    }
    return timeScale;
}

bool UpdatePlayerSirenPitch() {
    const float timeScale = PlayerSirenTimeScale();
    const int timeScalePitchCents = static_cast<int>(
        std::lround(
            kCentsPerOctave *
            std::log2(timeScale)));
    const int pitchCents =
        g_playerSirenBasePitchCents +
        timeScalePitchCents;
    if (pitchCents == g_playerSirenPitchCents) {
        return false;
    }

    g_playerSirenActiveMixer.SetPitchCents(pitchCents);
    g_playerSirenPitchCents =
        g_playerSirenActiveMixer.PitchCents();
    return true;
}

void UpdatePlayerSirenMixer() {
    const bool pitchChanged = UpdatePlayerSirenPitch();
    const bool shouldMute =
        IsGameAudioPaused() ||
        !PolicePlayerMode(nullptr, nullptr);
    const bool muteChanged =
        shouldMute != g_playerSirenMixerMuted;
    if (muteChanged) {
        SetPlayerSirenMixerMuted(shouldMute);
    } else if (pitchChanged) {
        SubmitPlayerSirenMixer();
    }
}

void CPA_CDECL HookSetSoundControlFlag(
    int enabled, int flagIndex, int source) {
    constexpr int kPauseMenuFlagIndex = 1;
    const bool pauseTransition =
        flagIndex == kPauseMenuFlagIndex;

    // HUD updates stop before the pause menu becomes active. Mute the
    // existing voice first so the gain reaches the audio backend while the
    // normal CARSFX update path is still running.
    if (pauseTransition && enabled != 0) {
        SetPlayerSirenMixerMuted(true);
    }

    g_originalSetSoundControlFlag(enabled, flagIndex, source);

    // Restore only after the game has cleared its native pause state. The
    // regular detector remains authoritative if the clear was rejected.
    if (pauseTransition && enabled == 0) {
        UpdatePlayerSirenMixer();
    }
}

void UpdatePoliceSirenBackingState() {
    if (!g_policeSirenEnabled) return;
    void* playerSimable = nullptr;
    if (!PolicePlayerMode(nullptr, &playerSimable)) return;

    // A pursuit can contain several cops whose siren modes change on
    // different frames. Mirroring whichever CopCar happens to be first
    // repeatedly resets the player's native siren voice before it starts.
    // The player owns one stable voice, controlled by ActiveState in the INI.
    g_liveSirenState = g_sirenOnState;
    if (!g_sirenConfiguredStateLogged) {
        DebugWrite("player siren uses stable configured audio state");
        g_sirenConfiguredStateLogged = true;
    }

    auto** components =
        reinterpret_cast<game::ActiveVehicleAudioComponent**>(
        *reinterpret_cast<std::uintptr_t*>(
            Rebase(
                game::address::global::
                    ActiveVehicleAudioComponents)));
    const int count = *reinterpret_cast<int*>(
        Rebase(
            game::address::global::
                ActiveVehicleAudioComponentCount));
    if (!components || count <= 0 || count > kMaxActiveVehicleComponents ||
        !IsReadable(components, static_cast<std::size_t>(count) * sizeof(void*))) {
        return;
    }
    for (int i = 0; i < count; ++i) {
        auto* component = components[i];
        if (!IsReadable(
                component,
                game::ActiveVehicleAudioComponent::MinimumReadableSize)) {
            continue;
        }
        auto* body = component->Vehicle();
        auto* audioState = component->State();
        if (!g_copAudioStateDumped && IsReadable(body) &&
            *reinterpret_cast<void**>(body) ==
                reinterpret_cast<void*>(
                    Rebase(game::address::vtable::CopVehicle))) {
            DebugAudioState("AI CopCar", audioState);
            g_copAudioStateDumped = true;
        }
        if (!IsReadable(body, 0x38u) ||
            body->Simable() != playerSimable) {
            continue;
        }
        if (!IsReadable(
                audioState,
                game::VehicleAudioState::MinimumReadableSize)) {
            continue;
        }
        auto* currentOwner = FindPlayerCarSfxContainer(audioState);
        if (currentOwner) {
            EnsurePlayerSiren(currentOwner, audioState);
        }
        if (!g_sirenAudioComponentLogged) {
            DebugWrite("player vehicle audio state found");
            g_sirenAudioComponentLogged = true;
        }
        if (!g_playerAudioStateDumped) {
            DebugAudioState("police player", audioState);
            g_playerAudioStateDumped = true;
        }
        if (!g_sirenControllerStateDumped) {
            char line[160]{};
            wsprintfA(
                line,
                "CARSFX_Siren bind calls observed: %ld",
                g_carSfxSirenBindCount);
            DebugWrite(line);

            const bool hasPlayerController =
                IsReadable(
                    g_lastPlayerSirenController,
                    game::CarSfxSiren::Size) &&
                IsReadable(
                    g_lastPlayerSirenOwner,
                    game::CarSfxContainer::MinimumReadableSize) &&
                IsCarSfxSiren(g_lastPlayerSirenController) &&
                g_lastPlayerSirenOwner->State() == audioState;
            if (hasPlayerController) {
                DebugSirenController(
                    "police player", g_lastPlayerSirenController,
                    g_lastPlayerSirenOwner);
                DebugSirenMixer(
                    g_lastPlayerSirenController->ActiveMixer(),
                    g_lastPlayerSirenController->Voice());
                DebugWrite(
                    "player CARSFX_Siren is bound to the active audio state");
            } else {
                DebugWrite(
                    "no current native CARSFX_Siren controller for the player");
            }
            g_sirenControllerStateDumped = true;
        }
        void* vtable = *reinterpret_cast<void**>(body);
        if (vtable == reinterpret_cast<void*>(
                          Rebase(game::address::vtable::CopVehicle)) &&
            !g_sirenCopBodyLogged) {
            DebugWrite("player uses the native CopCar physics body");
            g_sirenCopBodyLogged = true;
        } else if (
            vtable ==
                reinterpret_cast<void*>(
                    Rebase(game::address::vtable::PlayerVehicle)) &&
            !g_sirenPlayerBodyLogged) {
            DebugWrite("player uses the native PlayerCar physics body");
            g_sirenPlayerBodyLogged = true;
        } else if (
            vtable ==
                reinterpret_cast<void*>(
                    Rebase(game::address::vtable::AiVehicle)) &&
            !g_sirenAIBodyLogged) {
            DebugWrite("player uses the native AICar physics body");
            g_sirenAIBodyLogged = true;
        }
        return;
    }
}

void CPA_THISCALL HookHudTick(
    void* self, std::uint32_t argument1, std::uint32_t argument2) {
    InstallAbilityKeyPatches();
    UpdateController();
    UpdatePoliceSirenBackingState();
    UpdatePlayerSirenMixer();
    g_originalHudTick(self, argument1, argument2);
    // Apply after the stock tick so a local-player pursuit writer cannot
    // restore BUSTED/EVADE values during this HUD pass.
    ApplyPursuitHud(self);
}

bool CPA_THISCALL HookBuildVehicleAudioSnapshot(
    game::ActiveVehicleAudioComponent* component,
    game::VehicleAudioSnapshot* snapshot) {
    const bool built =
        g_originalBuildVehicleAudioSnapshot(component, snapshot);
    if (!g_sirenHookHitLogged) {
        DebugWrite("final vehicle audio snapshot hook is receiving frames");
        g_sirenHookHitLogged = true;
    }

    if (!built || !g_policeSirenEnabled ||
        !IsReadable(
            component,
            game::ActiveVehicleAudioComponent::MinimumReadableSize) ||
        !IsReadable(
            snapshot,
            game::VehicleAudioSnapshot::MinimumReadableSize)) {
        return built;
    }

    auto* vehicle = component->Vehicle();
    if (!IsReadable(
            vehicle, game::PhysicsVehicle::MinimumReadableSize)) {
        return built;
    }

    void* playerSimable = nullptr;
    if (!PolicePlayerMode(nullptr, &playerSimable) ||
        vehicle->Simable() != playerSimable) {
        return built;
    }

    snapshot->SirenMode() = g_liveSirenState;
    if (!g_sirenStateAppliedLogged) {
        DebugWrite("final player siren mode committed to audio snapshot");
        g_sirenStateAppliedLogged = true;
    }
    return built;
}

void CPA_THISCALL HookInitializeCarSfxContainer(
    void* self, std::uint32_t componentMask) {
    g_originalInitializeCarSfxContainer(self, componentMask);
    if (!IsReadable(
            self, game::CarSfxContainer::MinimumReadableSize)) {
        return;
    }
    const LONG sequence =
        InterlockedIncrement(&g_carSfxContainerRecordIndex);
    InterlockedExchangePointer(
        reinterpret_cast<void* volatile*>(
            &g_recentCarSfxContainers[
                static_cast<unsigned>(sequence) %
                (sizeof(g_recentCarSfxContainers) /
                 sizeof(g_recentCarSfxContainers[0]))]),
        self);
}

void CPA_THISCALL HookCarSfxSirenBind(void* self, void* owner) {
    g_originalCarSfxSirenBind(self, owner);
    auto* siren = static_cast<game::CarSfxSiren*>(self);
    auto* container = static_cast<game::CarSfxContainer*>(owner);
    if (!IsReadable(siren, game::CarSfxSiren::Size) ||
        !IsReadable(
            container,
            game::CarSfxContainer::MinimumReadableSize)) {
        return;
    }
    InterlockedIncrement(&g_carSfxSirenBindCount);

    // The stock binder deliberately leaves the secondary vehicle link null
    // for owner type 0 (the player).  The CARSFX manager uses this link to
    // activate and spatialize the controller, so a police player can have a
    // valid siren mode while the siren object remains silent.
    auto* context = container->Context();
    auto* audioState = container->State();
    const bool isPlayerSiren =
        (IsReadable(context, 0x10u) && context->OwnerType() == 0) ||
        (IsReadable(
             audioState,
             game::VehicleAudioState::MinimumReadableSize) &&
         audioState->Type() == 0);
    if (!isPlayerSiren) return;
    g_lastPlayerSirenController = siren;
    g_lastPlayerSirenOwner = container;
    if (!g_enabled || !g_policeSirenEnabled) return;
    siren->ActiveOwner() = container;
    if (!g_nativeSirenBindLogged) {
        DebugWrite(
            "native player CARSFX_Siren bound before mixer initialization");
        g_nativeSirenBindLogged = true;
    }
}

void ClearLegacyPersonalTarget(void* copGoalThis) {
    if (!copGoalThis) return;
    auto* vehiclePart =
        static_cast<std::uint8_t*>(copGoalThis) -
        game::layout::CopGoalVehicleDelta;
    using Fn = void*(CPA_THISCALL*)(void*);
    const auto getTarget =
        VirtualFunction<Fn>(vehiclePart, game::slot::LegacyGetTarget);
    Clear(getTarget ? getTarget(vehiclePart) : nullptr);
}

void CPA_THISCALL HookSetCopGoal(
    void* self, void* requestedTarget, void* requestedSimable) {
    void* playerVehicle = nullptr;
    void* playerSimable = nullptr;
    if (!PolicePlayerMode(&playerVehicle, &playerSimable)) {
        g_originalSetCopGoal(self, requestedTarget, requestedSimable);
        return;
    }
    void* candidate = requestedSimable;
    if (!candidate) candidate = TargetSimable(requestedTarget);
    if (candidate != playerSimable) {
        g_originalSetCopGoal(self, requestedTarget, requestedSimable);
        return;
    }
    if (g_pursuitTargetCount == 0) {
        RefreshPursuitTargets(playerVehicle, playerSimable);
    }
    auto* ai = static_cast<std::uint8_t*>(self) -
        game::layout::CopGoalVehicleDelta;
    auto* replacement =
        IsPoliceAi(ai)
            ? SelectBalancedTarget(AiVehicleObject(ai))
            : FindPursuitTarget(SelectStableRacer(playerVehicle));
    if (replacement) {
        ++replacement->assignedCops;
        g_originalSetCopGoal(
            self, nullptr, replacement->simable);
    } else {
        ClearLegacyPersonalTarget(self);
    }
}

void CPA_CDECL HookScriptSpawnCop(
    void* requestedElement, const char* vehicleName,
    bool inPursuit, bool roadBlock) {
    void* playerVehicle = nullptr;
    void* playerSimable = nullptr;
    if (PolicePlayerMode(&playerVehicle, &playerSimable) &&
        requestedElement == playerSimable) {
        void* racer = SelectStableRacer(playerVehicle);
        if (racer) requestedElement = racer;
    }
    g_originalScriptSpawnCop(
        requestedElement, vehicleName, inPursuit, roadBlock);
}

bool InstallScriptSpawnCopDetour() {
    if (g_scriptSpawnCopHookInstalled) return true;
    auto* target = reinterpret_cast<std::uint8_t*>(
        Rebase(game::address::function::ScriptSpawnCop));
    if (!IsReadable(target, sizeof(kExpectedScriptSpawnCopPrologue)) ||
        std::memcmp(
            target, kExpectedScriptSpawnCopPrologue,
            sizeof(kExpectedScriptSpawnCopPrologue)) != 0) {
        DebugWrite(
            "script SpawnCop signature mismatch; spawn-origin redirect disabled");
        return false;
    }

    constexpr std::size_t stolenSize =
        sizeof(kExpectedScriptSpawnCopPrologue);
    auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr, stolenSize + 5, MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE));
    if (!trampoline) return false;
    std::memcpy(trampoline, target, stolenSize);
    trampoline[stolenSize] = 0xE9;
    const std::int32_t jumpBack = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(target + stolenSize) -
        reinterpret_cast<std::intptr_t>(
            trampoline + stolenSize + 5));
    std::memcpy(
        trampoline + stolenSize + 1, &jumpBack,
        sizeof(jumpBack));
    g_scriptSpawnCopTrampoline = trampoline;
    g_originalScriptSpawnCop =
        reinterpret_cast<ScriptSpawnCopFn>(trampoline);

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            target, stolenSize, PAGE_EXECUTE_READWRITE,
            &oldProtect)) {
        g_originalScriptSpawnCop = nullptr;
        g_scriptSpawnCopTrampoline = nullptr;
        VirtualFree(trampoline, 0, MEM_RELEASE);
        return false;
    }
    target[0] = 0xE9;
    const std::int32_t jumpToHook = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(&HookScriptSpawnCop) -
        reinterpret_cast<std::intptr_t>(target + 5));
    std::memcpy(target + 1, &jumpToHook, sizeof(jumpToHook));
    for (std::size_t i = 5; i < stolenSize; ++i) {
        target[i] = 0x90;
    }
    DWORD ignored = 0;
    VirtualProtect(target, stolenSize, oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), target, stolenSize);

    g_scriptSpawnCopHookInstalled = true;
    DebugWrite(
        "script SpawnCop origin redirected to focused AI racer");
    return true;
}

bool InstallSetCopGoalDetour() {
    auto* target = reinterpret_cast<std::uint8_t*>(
        Rebase(game::address::function::SetAiCopPursuitGoal));
    if (!IsReadable(target, sizeof(kExpectedSetCopGoalPrologue)) ||
        std::memcmp(target, kExpectedSetCopGoalPrologue,
                    sizeof(kExpectedSetCopGoalPrologue)) != 0) {
        DebugWrite("SetAICopPursuitGoal signature mismatch; fallback disabled");
        return false;
    }
    constexpr std::size_t stolenSize = sizeof(kExpectedSetCopGoalPrologue);
    auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr, stolenSize + 5, MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE));
    if (!trampoline) return false;
    std::memcpy(trampoline, target, stolenSize);
    trampoline[stolenSize] = 0xE9;
    const std::int32_t jumpBack = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(target + stolenSize) -
        reinterpret_cast<std::intptr_t>(trampoline + stolenSize + 5));
    std::memcpy(trampoline + stolenSize + 1, &jumpBack, sizeof(jumpBack));

    DWORD oldProtect = 0;
    if (!VirtualProtect(target, stolenSize, PAGE_EXECUTE_READWRITE,
                        &oldProtect)) {
        VirtualFree(trampoline, 0, MEM_RELEASE);
        return false;
    }
    target[0] = 0xE9;
    const std::int32_t jumpToHook = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(&HookSetCopGoal) -
        reinterpret_cast<std::intptr_t>(target + 5));
    std::memcpy(target + 1, &jumpToHook, sizeof(jumpToHook));
    for (std::size_t i = 5; i < stolenSize; ++i) target[i] = 0x90;
    DWORD ignored = 0;
    VirtualProtect(target, stolenSize, oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), target, stolenSize);
    g_trampoline = trampoline;
    g_originalSetCopGoal = reinterpret_cast<SetCopGoalFn>(trampoline);
    DebugWrite("cop-goal fallback hook installed");
    return true;
}

bool InstallHudTickHook() {
    auto** slot = reinterpret_cast<void**>(
        Rebase(game::address::vtable::HudWidgetArray) + sizeof(void*));
    if (!IsReadable(slot)) {
        DebugWrite("unsupported speed.exe: HUD tick vtable mismatch");
        return false;
    }
    if (*slot != reinterpret_cast<void*>(
                     Rebase(game::address::function::HudWidgetArrayTick))) {
        if (IsExternalExecutableHook(*slot)) {
            DebugWrite("HUD tick already hooked; keeping the active controller");
            return true;
        }
        DebugWrite("unsupported speed.exe: HUD tick vtable mismatch");
        return false;
    }
    DWORD oldProtect = 0;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &oldProtect)) {
        DebugWrite("failed to make HUD vtable writable");
        return false;
    }
    g_originalHudTick = reinterpret_cast<HudTickFn>(*slot);
    *slot = reinterpret_cast<void*>(&HookHudTick);
    DWORD ignored = 0;
    VirtualProtect(slot, sizeof(void*), oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), slot, sizeof(void*));
    DebugWrite("HUD pursuit controller hook installed");
    return true;
}

bool InstallFinalAudioSnapshotHook() {
    if (g_finalAudioSnapshotHookInstalled) return true;
    if (!g_policeSirenEnabled) {
        DebugWrite("player police siren disabled in INI");
        return true;
    }

    auto* call = reinterpret_cast<std::uint8_t*>(
        Rebase(game::address::callsite::BuildVehicleAudioSnapshot));
    if (!IsReadable(call, sizeof(kExpectedBuildAudioSnapshotCall)) ||
        std::memcmp(
            call, kExpectedBuildAudioSnapshotCall,
            sizeof(kExpectedBuildAudioSnapshotCall)) != 0) {
        DebugWrite(
            "unsupported speed.exe: final audio snapshot call mismatch; "
            "player siren state hook disabled");
        return false;
    }

    g_originalBuildVehicleAudioSnapshot =
        reinterpret_cast<BuildVehicleAudioSnapshotFn>(
            Rebase(
                game::address::function::BuildVehicleAudioSnapshot));

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            call, sizeof(kExpectedBuildAudioSnapshotCall),
            PAGE_EXECUTE_READWRITE, &oldProtect)) {
        DebugWrite("failed to make final audio snapshot call writable");
        return false;
    }
    const std::int32_t jumpToHook = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(
            &HookBuildVehicleAudioSnapshot) -
        reinterpret_cast<std::intptr_t>(call + 5));
    call[0] = 0xE8;
    std::memcpy(call + 1, &jumpToHook, sizeof(jumpToHook));
    DWORD ignored = 0;
    VirtualProtect(
        call, sizeof(kExpectedBuildAudioSnapshotCall),
        oldProtect, &ignored);
    FlushInstructionCache(
        GetCurrentProcess(), call,
        sizeof(kExpectedBuildAudioSnapshotCall));

    g_finalAudioSnapshotHookInstalled = true;
    DebugWrite("final player siren audio snapshot hook installed");
    return true;
}

bool InstallSoundControlFlagHook() {
    if (g_soundControlFlagHookInstalled) return true;
    if (!g_policeSirenEnabled) return true;

    auto* target = reinterpret_cast<std::uint8_t*>(
        Rebase(game::address::function::SetSoundControlFlag));
    if (!IsReadable(
            target,
            sizeof(kExpectedSetSoundControlFlagPrologue)) ||
        std::memcmp(
            target, kExpectedSetSoundControlFlagPrologue,
            sizeof(kExpectedSetSoundControlFlagPrologue)) != 0) {
        DebugWrite(
            "unsupported speed.exe: sound-control flag signature mismatch; "
            "pause-transition siren hook disabled");
        return false;
    }

    constexpr std::size_t stolenSize =
        sizeof(kExpectedSetSoundControlFlagPrologue);
    auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr, stolenSize + 5, MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE));
    if (!trampoline) return false;
    std::memcpy(trampoline, target, stolenSize);
    trampoline[stolenSize] = 0xE9;
    const std::int32_t jumpBack = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(target + stolenSize) -
        reinterpret_cast<std::intptr_t>(
            trampoline + stolenSize + 5));
    std::memcpy(
        trampoline + stolenSize + 1, &jumpBack,
        sizeof(jumpBack));
    g_setSoundControlFlagTrampoline = trampoline;
    g_originalSetSoundControlFlag =
        reinterpret_cast<SetSoundControlFlagFn>(trampoline);

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            target, stolenSize, PAGE_EXECUTE_READWRITE,
            &oldProtect)) {
        g_originalSetSoundControlFlag = nullptr;
        g_setSoundControlFlagTrampoline = nullptr;
        VirtualFree(trampoline, 0, MEM_RELEASE);
        return false;
    }
    target[0] = 0xE9;
    const std::int32_t jumpToHook = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(
            &HookSetSoundControlFlag) -
        reinterpret_cast<std::intptr_t>(target + 5));
    std::memcpy(
        target + 1, &jumpToHook, sizeof(jumpToHook));
    DWORD ignored = 0;
    VirtualProtect(target, stolenSize, oldProtect, &ignored);
    FlushInstructionCache(
        GetCurrentProcess(), target, stolenSize);

    g_soundControlFlagHookInstalled = true;
    DebugWrite("sound-control pause transition hook installed");
    return true;
}

bool InstallCarSfxSirenBindHook() {
    if (g_carSfxBindHookInstalled) return true;
    if (!g_policeSirenEnabled) return true;
    auto** slot = reinterpret_cast<void**>(
        Rebase(game::address::vtable::CarSfxSiren) +
        game::slot::CarSfxBind * sizeof(void*));
    if (!IsReadable(slot) ||
        *slot != reinterpret_cast<void*>(
                     Rebase(game::address::function::BindCarSfxSiren))) {
        DebugWrite(
            "unsupported speed.exe: CARSFX_Siren bind vtable mismatch; "
            "player siren controller activation disabled");
        return false;
    }
    DWORD oldProtect = 0;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &oldProtect)) {
        DebugWrite("failed to make CARSFX_Siren vtable writable");
        return false;
    }
    g_originalCarSfxSirenBind = reinterpret_cast<CarSfxBindFn>(*slot);
    *slot = reinterpret_cast<void*>(&HookCarSfxSirenBind);
    DWORD ignored = 0;
    VirtualProtect(slot, sizeof(void*), oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), slot, sizeof(void*));
    g_carSfxBindHookInstalled = true;
    DebugWrite("CARSFX_Siren player binding hook installed");
    return true;
}

bool InstallCarSfxContainerRecorderHook() {
    if (g_carSfxContainerHookInstalled || !g_policeSirenEnabled) return true;
    auto* target = reinterpret_cast<std::uint8_t*>(
        Rebase(game::address::function::InitializeCarSfxContainer));
    if (!IsReadable(target, sizeof(kExpectedInitializeCarSfxPrologue)) ||
        std::memcmp(
            target, kExpectedInitializeCarSfxPrologue,
            sizeof(kExpectedInitializeCarSfxPrologue)) != 0) {
        DebugWrite(
            "unsupported speed.exe: CARSFX container initializer mismatch; "
            "late player siren disabled");
        return false;
    }

    constexpr std::size_t stolenSize =
        sizeof(kExpectedInitializeCarSfxPrologue);
    auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr, stolenSize + 5, MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE));
    if (!trampoline) return false;
    std::memcpy(trampoline, target, stolenSize);
    trampoline[stolenSize] = 0xE9;
    const std::int32_t jumpBack = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(target + stolenSize) -
        reinterpret_cast<std::intptr_t>(
            trampoline + stolenSize + 5));
    std::memcpy(
        trampoline + stolenSize + 1, &jumpBack,
        sizeof(jumpBack));
    g_carSfxContainerTrampoline = trampoline;
    g_originalInitializeCarSfxContainer =
        reinterpret_cast<InitializeCarSfxContainerFn>(trampoline);

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            target, stolenSize, PAGE_EXECUTE_READWRITE, &oldProtect)) {
        g_originalInitializeCarSfxContainer = nullptr;
        g_carSfxContainerTrampoline = nullptr;
        VirtualFree(trampoline, 0, MEM_RELEASE);
        return false;
    }
    target[0] = 0xE9;
    const std::int32_t jumpToHook = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(
            &HookInitializeCarSfxContainer) -
        reinterpret_cast<std::intptr_t>(target + 5));
    std::memcpy(target + 1, &jumpToHook, sizeof(jumpToHook));
    for (std::size_t i = 5; i < stolenSize; ++i) {
        target[i] = 0x90;
    }
    DWORD ignored = 0;
    VirtualProtect(target, stolenSize, oldProtect, &ignored);
    FlushInstructionCache(
        GetCurrentProcess(), target, stolenSize);

    g_carSfxContainerHookInstalled = true;
    DebugWrite("CARSFX completed-container recorder hook installed");
    return true;
}

int ParseKey(const char* text, int fallback) {
    if (!text) return fallback;
    while (*text == ' ' || *text == '\t') ++text;
    if (text[0] && !text[1]) {
        char c = text[0];
        if (c >= 'a' && c <= 'z') c -= 32;
        if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z')) return c;
    }
    if ((text[0] == 'F' || text[0] == 'f') &&
        text[1] >= '1' && text[1] <= '9') {
        int number = text[1] - '0';
        if (text[2] >= '0' && text[2] <= '9') number = number * 10 + text[2] - '0';
        if (number >= 1 && number <= 24) return VK_F1 + number - 1;
    }
    const char numpad[] = "NUMPAD";
    bool isNumpad = true;
    for (int i = 0; i < 6; ++i) {
        char c = text[i];
        if (c >= 'a' && c <= 'z') c -= 32;
        if (!c || c != numpad[i]) isNumpad = false;
    }
    if (isNumpad && text[6] >= '0' && text[6] <= '9' && !text[7]) {
        return VK_NUMPAD0 + text[6] - '0';
    }
    if (lstrcmpiA(text, "SPACE") == 0) return VK_SPACE;
    if (lstrcmpiA(text, "SHIFT") == 0) return VK_SHIFT;
    if (lstrcmpiA(text, "CTRL") == 0) return VK_CONTROL;
    if (lstrcmpiA(text, "ALT") == 0) return VK_MENU;

    int base = 10;
    if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
        base = 16;
        text += 2;
    }
    int value = 0;
    bool parsed = false;
    for (; *text; ++text) {
        int digit = -1;
        if (*text >= '0' && *text <= '9') digit = *text - '0';
        else if (base == 16 && *text >= 'a' && *text <= 'f') digit = *text - 'a' + 10;
        else if (base == 16 && *text >= 'A' && *text <= 'F') digit = *text - 'A' + 10;
        else if (*text == ' ' || *text == '\t') break;
        else return fallback;
        value = value * base + digit;
        parsed = true;
    }
    return parsed && value > 0 && value <= 255 ? value : fallback;
}

int ReadKey(const char* name, const char* fallback) {
    char value[64]{};
    GetPrivateProfileStringA(
        "PoliceAbilities", name, fallback, value, sizeof(value),
        "SCRIPTS\\CopPlayerAlly.ini");
    return ParseKey(value, ParseKey(fallback, 0));
}

void LoadConfiguration() {
    constexpr const char* ownIni = "SCRIPTS\\CopPlayerAlly.ini";
    constexpr const char* reworkIni = "SCRIPTS\\ReworkExtrasSettings.ini";
    g_enabled = GetPrivateProfileIntA("CopPlayerAlly", "Enabled", 1, ownIni) != 0;
    g_requirePursuitRaces = GetPrivateProfileIntA(
        "CopPlayerAlly", "RequirePursuitRaces", 1, ownIni) != 0;
    g_debugLog =
        GetPrivateProfileIntA("CopPlayerAlly", "DebugLog", 0, ownIni) != 0;
    g_ignoreTrackBarriers = GetPrivateProfileIntA(
        "CopPlayerAlly", "IgnoreTrackBarriers", 1, ownIni) != 0;
    g_showTargetInfo = GetPrivateProfileIntA(
        "CopPlayerAlly", "ShowTargetInfo", 0, ownIni) != 0;
    g_debugTargetOverlay = GetPrivateProfileIntA(
        "CopPlayerAlly", "DebugTargetOverlay", 1, ownIni) != 0;
    g_policeSirenEnabled = GetPrivateProfileIntA(
        "PoliceSiren", "Enabled", 1, ownIni) != 0;
    const int sirenState = GetPrivateProfileIntA(
        "PoliceSiren", "ActiveState", kDefaultSirenOn, ownIni);
    g_sirenOnState =
        sirenState < 0 || sirenState > 3
            ? kDefaultSirenOn
            : sirenState;
    g_liveSirenState = g_sirenOnState;
    const int sirenVolume = GetPrivateProfileIntA(
        "PoliceSiren", "Volume", 100, ownIni);
    g_sirenVolumePercent =
        sirenVolume < 0
            ? 0
            : (sirenVolume > 100 ? 100 : sirenVolume);
    const int interval = GetPrivateProfileIntA(
        "CopPlayerAlly", "RetargetIntervalMs",
        static_cast<int>(kDefaultRetargetIntervalMs), ownIni);
    g_retargetIntervalMs = interval < 50 ? 50u : static_cast<DWORD>(interval);
    g_reworkPursuitRacesEnabled = GetPrivateProfileIntA(
        "ReworkExtras", "EnablePursuitRaces", 0, reworkIni) != 0;
    g_abilityKeys[0].source = ReadKey("HelicopterKey", "1");
    g_abilityKeys[1].source = ReadKey("RoadblockKey", "2");
    g_abilityKeys[2].source = ReadKey("SpikeStripKey", "3");
    g_abilityKeys[3].source = ReadKey("AirMunitionsKey", "4");
}

DWORD WINAPI InitializePlugin(void*) {
    g_imageBase = reinterpret_cast<std::uintptr_t>(GetModuleHandleA(nullptr));
    LoadConfiguration();
    if (!g_enabled) {
        DebugWrite("disabled in CopPlayerAlly.ini");
        return 0;
    }
    // CARSFX controllers can be constructed during the initial world load,
    // before the delayed gameplay hooks are safe to install.
    // The stock CARSFX mixer route table has no player entry for the siren.
    // Injecting bit 17 into the construction mask reaches that missing route
    // and crashes in the native mixer pass, so keep the early mask hook
    // disabled. Player siren work must happen only after container setup.
    InstallCarSfxSirenBindHook();
    InstallCarSfxContainerRecorderHook();
    Sleep(2000);
    // Wine can establish the process working directory shortly after ASI
    // loading. Reload here so relative INI/log paths use the final game CWD.
    LoadConfiguration();
    DebugWrite("initialization delay complete; configuration reloaded");
    if (!g_enabled) {
        DebugWrite("disabled in CopPlayerAlly.ini");
        return 0;
    }
    InstallCarSfxSirenBindHook();
    InstallCarSfxContainerRecorderHook();
    if (!InstallHudTickHook()) return 0;
    InstallFinalAudioSnapshotHook();
    InstallSoundControlFlagHook();
    // The HUD vtable signature above identifies the supported executable.
    // Other ASI mods may already detour the barrier functions, so requiring
    // their original first bytes would incorrectly disable interoperability.
    g_barrierFunctionsSupported =
        IsReadable(
            reinterpret_cast<void*>(
                Rebase(game::address::function::EnableTrackBarriers)),
            1) &&
        IsReadable(
            reinterpret_cast<void*>(
                Rebase(game::address::function::DisableTrackBarriers)),
            1);
    if (g_ignoreTrackBarriers && !g_barrierFunctionsSupported) {
        DebugWrite("barrier functions unavailable; track-barrier bypass disabled");
    }
    InstallSetCopGoalDetour();
    InstallScriptSpawnCopDetour();
    return 0;
}

}  // namespace

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        HANDLE thread =
            CreateThread(nullptr, 0, InitializePlugin, nullptr, 0, nullptr);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
