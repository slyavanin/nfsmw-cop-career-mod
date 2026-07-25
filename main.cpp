#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace {

constexpr std::uintptr_t kPreferredImageBase = 0x00400000u;
constexpr std::uintptr_t kSetCopGoalAddress = 0x0042AB80u;
constexpr std::uintptr_t kAcquireTargetAddress = 0x00423860u;
constexpr std::uintptr_t kClearTargetAddress = 0x00409E60u;
constexpr std::uintptr_t kRaceStatusAddress = 0x0091E000u;
constexpr std::uintptr_t kIVehicleHandleAddress = 0x004040E0u;
constexpr std::uintptr_t kFindInterfaceAddress = 0x005D59F0u;
constexpr std::uintptr_t kGameGetPlayerElementAddress = 0x00612370u;
constexpr std::uintptr_t kGameGetRacerElementAddress = 0x0060DB60u;
constexpr std::uintptr_t kHudWidgetArrayVtable = 0x008A2538u;
constexpr std::uintptr_t kHudWidgetArrayTick = 0x0058CA30u;
constexpr std::uintptr_t kPlayerVehicleStateVtable = 0x008AC06Cu;
constexpr std::uintptr_t kPlayerVehicleStateUpdate = 0x00694640u;
constexpr std::uintptr_t kCopVehicleStateVtable = 0x008AC0B4u;
constexpr std::uintptr_t kCopVehicleStateUpdate = 0x00694660u;
constexpr std::uintptr_t kAIVehicleStateVtable = 0x008AC0FCu;
constexpr std::uintptr_t kAIVehicleStateUpdate = 0x00694700u;
constexpr std::uintptr_t kCarSfxSirenVtable = 0x00899954u;
constexpr std::uintptr_t kCarSfxSirenBind = 0x004DEE80u;
constexpr std::uintptr_t kCreateCarSfxComponentAddress = 0x004E5770u;
constexpr std::uintptr_t kCreateCarSfxSirenAddress = 0x004F8750u;
constexpr std::uintptr_t kInitializeCarSfxContainerAddress = 0x004F4AC0u;
constexpr std::uintptr_t kActiveVehicleComponentsAddress = 0x00913E74u;
constexpr std::uintptr_t kActiveVehicleComponentCountAddress = 0x00913E7Cu;
constexpr std::uintptr_t kEnableBinBarriersAddress = 0x005E3020u;
constexpr std::uintptr_t kDisableBinBarriersAddress = 0x005E3030u;

constexpr std::size_t kRaceInfoOffset = 0x18u;
constexpr std::size_t kRaceInfoStride = 0x194u;
constexpr std::size_t kRaceCountOffset = 0x1958u;
constexpr std::size_t kRacePlayModeOffset = 0x1960u;
constexpr std::size_t kRaceActivelyRacingOffset = 0x198Au;
constexpr std::size_t kTargetSimableOffset = 0x1Cu;
constexpr std::size_t kCopGoalVehicleDelta = 0x70Cu;
constexpr std::size_t kLegacyGetTargetSlot = 0x64u / sizeof(void*);

constexpr std::size_t kVehicleAiSlot = 43;
constexpr std::size_t kAiPursuitSlot = 41;
constexpr std::size_t kPursuitTargetSlot = 2;
constexpr std::size_t kPlayerVehicleStateUpdateSlot = 10;
constexpr std::size_t kCarSfxBindSlot = 5;
constexpr int kCarSfxSirenComponentBit = 17;

constexpr int kPlayModeRacing = 1;
constexpr std::size_t kPhysicsVehicleSimableOffset = 0x34u;
// CARSFX_Siren reads VehicleState::sirenMode at +0x1F4.  The temporary
// vehicle-audio frame copied into that field stores the same value at +0x38.
constexpr std::size_t kAudioSirenStateOffset = 0x38u;
constexpr std::size_t kAudioComponentBodyOffset = 0x08u;
constexpr std::size_t kAudioComponentStateOffset = 0x14u;
constexpr std::size_t kPersistentAudioSirenStateOffset = 0x1F4u;
constexpr int kDefaultSirenOn = 1;
constexpr DWORD kDefaultRetargetIntervalMs = 250;
constexpr int kMaxRaceEntries = 16;
constexpr int kMaxActiveVehicleComponents = 128;

constexpr std::uint8_t kExpectedSetCopGoalPrologue[] = {
    0x53, 0x8B, 0xD9, 0x8B, 0x83, 0xF4, 0xF8, 0xFF, 0xFF
};
constexpr std::uint8_t kExpectedCreateCarSfxPrologue[] = {
    0x51, 0x53, 0x8B, 0x1D, 0xBC, 0x48, 0x91, 0x00
};
constexpr std::uint8_t kExpectedInitializeCarSfxPrologue[] = {
    0x8B, 0x44, 0x24, 0x04, 0x56, 0x8B, 0xF1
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
using PlayerVehicleStateFn = void(CPA_THISCALL*)(void*, void*);
using CarSfxBindFn = void(CPA_THISCALL*)(void*, void*);
using CreateCarSfxComponentFn =
    void*(CPA_THISCALL*)(void*, int, int);
using CreateCarSfxSirenFn = void*(CPA_CDECL*)(int);
using InitializeCarSfxContainerFn =
    void(CPA_THISCALL*)(void*, std::uint32_t);
using BarrierFn = void(CPA_THISCALL*)(void*);

SetCopGoalFn g_originalSetCopGoal = nullptr;
HudTickFn g_originalHudTick = nullptr;
PlayerVehicleStateFn g_originalPlayerVehicleState = nullptr;
PlayerVehicleStateFn g_originalCopVehicleState = nullptr;
PlayerVehicleStateFn g_originalAIVehicleState = nullptr;
CarSfxBindFn g_originalCarSfxSirenBind = nullptr;
CreateCarSfxComponentFn g_originalCreateCarSfxComponent = nullptr;
InitializeCarSfxContainerFn g_originalInitializeCarSfxContainer = nullptr;
void* g_trampoline = nullptr;
void* g_carSfxCreateTrampoline = nullptr;
void* g_carSfxContainerTrampoline = nullptr;
std::uintptr_t g_imageBase = 0;
bool g_enabled = true;
bool g_requirePursuitRaces = true;
bool g_reworkPursuitRacesEnabled = true;
bool g_debugLog = false;
bool g_ignoreTrackBarriers = true;
bool g_policeSirenEnabled = true;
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
bool g_deferredSirenTickLogged = false;
bool g_deferredSirenRelinkLogged = false;
bool g_carSfxBindHookInstalled = false;
bool g_carSfxCreateHookInstalled = false;
bool g_carSfxContainerHookInstalled = false;
volatile LONG g_carSfxSirenBindCount = 0;
volatile LONG g_carSfxContainerRecordIndex = 0;
void* g_recentCarSfxContainers[256]{};
void* g_lastPlayerSirenController = nullptr;
void* g_lastPlayerSirenOwner = nullptr;
void* g_lastCopSirenController = nullptr;
void* g_lastCopSirenOwner = nullptr;
alignas(4) std::uint8_t g_playerSirenPrimaryMixer[0x40]{};
alignas(4) std::uint8_t g_playerSirenActiveMixer[0x40]{};
DWORD g_nextAbilityPatchAttemptAt = 0;
unsigned g_abilityPatchAttempts = 0;
DWORD g_retargetIntervalMs = kDefaultRetargetIntervalMs;
DWORD g_nextRetargetAt = 0;
int g_sirenOnState = kDefaultSirenOn;
int g_liveSirenState = kDefaultSirenOn;
void* g_focusRacer = nullptr;
bool g_wasPoliceMode = false;
int g_lastModeGate = -1;

KeyBinding g_abilityKeys[] = {
    {'1', VK_NUMPAD8, nullptr},
    {'2', VK_NUMPAD6, nullptr},
    {'3', VK_NUMPAD2, nullptr},
    {'4', VK_NUMPAD4, nullptr},
};

std::uintptr_t Rebase(std::uintptr_t preferredAddress) {
    return g_imageBase + (preferredAddress - kPreferredImageBase);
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

void DebugAudioState(const char* owner, const std::uint8_t* state) {
    if (!owner || !IsReadable(state, 0x22Eu)) return;
    char line[320]{};
    wsprintfA(
        line,
        "%s audio: ptr=%p type=%ld siren=%ld legacyA0=%ld "
        "flags90=%u 94=%u 95=%u 96=%u 97=%u 6c=%u enabled=%u "
        "words78=%08lX/%08lX/%08lX/%08lX/%08lX/%08lX",
        owner, state,
        *reinterpret_cast<const LONG*>(state + 0x228),
        *reinterpret_cast<const LONG*>(state + 0x1F4),
        *reinterpret_cast<const LONG*>(state + 0xA0),
        static_cast<unsigned>(state[0x90]),
        static_cast<unsigned>(state[0x94]),
        static_cast<unsigned>(state[0x95]),
        static_cast<unsigned>(state[0x96]),
        static_cast<unsigned>(state[0x97]),
        static_cast<unsigned>(state[0x6C]),
        static_cast<unsigned>(state[0x22D]),
        *reinterpret_cast<const DWORD*>(state + 0x78),
        *reinterpret_cast<const DWORD*>(state + 0x7C),
        *reinterpret_cast<const DWORD*>(state + 0x80),
        *reinterpret_cast<const DWORD*>(state + 0x84),
        *reinterpret_cast<const DWORD*>(state + 0x88),
        *reinterpret_cast<const DWORD*>(state + 0x8C));
    DebugWrite(line);
}

void DebugSirenController(
    const char* label, const void* controller, const void* owner) {
    if (!label || !IsReadable(controller, 0x3Cu) ||
        !IsReadable(owner, 0x38u)) {
        return;
    }
    const auto* bytes = static_cast<const std::uint8_t*>(controller);
    const auto* ownerBytes = static_cast<const std::uint8_t*>(owner);
    char line[320]{};
    wsprintfA(
        line,
        "%s CARSFX_Siren: self=%p owner=%p ownerType=%ld state=%p "
        "linkC=%p link10=%p primary14=%p active18=%p voice28=%p "
        "mode38=%ld",
        label, controller, owner,
        *reinterpret_cast<const LONG*>(ownerBytes + 0x14u),
        *reinterpret_cast<void* const*>(ownerBytes + 0x34u),
        *reinterpret_cast<void* const*>(bytes + 0x0Cu),
        *reinterpret_cast<void* const*>(bytes + 0x10u),
        *reinterpret_cast<void* const*>(bytes + 0x14u),
        *reinterpret_cast<void* const*>(bytes + 0x18u),
        *reinterpret_cast<void* const*>(bytes + 0x28u),
        *reinterpret_cast<const LONG*>(bytes + 0x38u));
    DebugWrite(line);
}

void DebugSirenMixer(const void* mixer, const void* voice) {
    if (!IsReadable(mixer, 0x0Cu)) return;
    const auto* mixerWords = static_cast<const DWORD*>(mixer);
    char line[320]{};
    if (IsReadable(voice, 0x28u)) {
        const auto* voiceWords = static_cast<const DWORD*>(voice);
        wsprintfA(
            line,
            "player siren mixer: %08lX/%08lX/%08lX "
            "voice: %08lX/%08lX/%08lX/%08lX/%08lX/%08lX/%08lX/%08lX",
            mixerWords[0], mixerWords[1], mixerWords[2],
            voiceWords[0], voiceWords[1], voiceWords[2], voiceWords[3],
            voiceWords[4], voiceWords[5], voiceWords[6], voiceWords[7]);
    } else {
        wsprintfA(
            line,
            "player siren mixer: %08lX/%08lX/%08lX voice unavailable",
            mixerWords[0], mixerWords[1], mixerWords[2]);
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
        reinterpret_cast<GetInterfaceHandleFn>(Rebase(kIVehicleHandleAddress));
    const auto findInterface =
        reinterpret_cast<FindInterfaceFn>(Rebase(kFindInterfaceAddress));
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
    const auto fn = VirtualFunction<Fn>(vehicle, kVehicleAiSlot);
    return fn ? fn(vehicle) : nullptr;
}

void* AiPursuit(void* ai) {
    using Fn = void*(CPA_THISCALL*)(void*);
    const auto fn = VirtualFunction<Fn>(ai, kAiPursuitSlot);
    return fn ? fn(ai) : nullptr;
}

void* PursuitTarget(void* pursuit) {
    using Fn = void*(CPA_THISCALL*)(void*);
    const auto fn = VirtualFunction<Fn>(pursuit, kPursuitTargetSlot);
    return fn ? fn(pursuit) : nullptr;
}

void* TargetSimable(void* target) {
    if (!IsReadable(target, kTargetSimableOffset + sizeof(void*))) return nullptr;
    return *reinterpret_cast<void**>(
        static_cast<std::uint8_t*>(target) + kTargetSimableOffset);
}

void Acquire(void* target, void* simable) {
    if (!target || !simable || TargetSimable(target) == simable) return;
    const auto fn = reinterpret_cast<TargetFn>(Rebase(kAcquireTargetAddress));
    fn(target, simable);
}

void Clear(void* target) {
    if (!target) return;
    const auto fn = reinterpret_cast<ClearTargetFn>(Rebase(kClearTargetAddress));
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
        Rebase(kGameGetPlayerElementAddress));
    return getPlayer ? getPlayer(0) : nullptr;
}

void* RacerSimable(int zeroBasedIndex) {
    const auto getRacer = reinterpret_cast<GetGameElementFn>(
        Rebase(kGameGetRacerElementAddress));
    // Game_GetRacerElement uses one-based racer indices.
    return getRacer ? getRacer(zeroBasedIndex + 1) : nullptr;
}

std::uint8_t* RaceStatus() {
    auto** slot = reinterpret_cast<void**>(Rebase(kRaceStatusAddress));
    if (!IsReadable(slot)) return nullptr;
    auto* status = static_cast<std::uint8_t*>(*slot);
    return IsReadable(status, kRaceActivelyRacingOffset + 1) ? status : nullptr;
}

bool RaceIsActive() {
    auto* status = RaceStatus();
    if (!status) return false;
    return *reinterpret_cast<int*>(status + kRacePlayModeOffset) ==
               kPlayModeRacing &&
           status[kRaceActivelyRacingOffset] != 0;
}

void SuppressTrackBarriers() {
    if (!g_ignoreTrackBarriers || !g_barrierFunctionsSupported ||
        g_barriersSuppressed) {
        return;
    }
    void* status = RaceStatus();
    if (!status) return;
    const auto disable = reinterpret_cast<BarrierFn>(
        Rebase(kDisableBinBarriersAddress));
    disable(status);
    g_barriersSuppressed = true;
    DebugWrite("race barriers disabled for police-player mode");
}

void RestoreTrackBarriers() {
    if (!g_barriersSuppressed) return;
    void* status = RaceStatus();
    if (status && g_barrierFunctionsSupported) {
        const auto enable = reinterpret_cast<BarrierFn>(
            Rebase(kEnableBinBarriersAddress));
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
    int count = *reinterpret_cast<int*>(status + kRaceCountOffset);
    if (count < 0) return false;
    if (count > kMaxRaceEntries) count = kMaxRaceEntries;
    for (int i = 0; i < count; ++i) {
        auto* info = status + kRaceInfoOffset + i * kRaceInfoStride;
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

void* SelectStableRacer(void* playerVehicle) {
    if (IsUsableRacer(g_focusRacer)) return g_focusRacer;
    if (g_focusRacer) DebugWrite("focus racer left the pursuit; selecting another");
    g_focusRacer = nullptr;

    const Vector3* origin = VehiclePosition(playerVehicle);
    if (!origin) return nullptr;
    float bestDistance = 3.402823466e+38F;
    auto* status = RaceStatus();
    if (!status) return nullptr;
    void* playerSimable = PlayerSimable();
    int count = *reinterpret_cast<int*>(status + kRaceCountOffset);
    if (count < 0) return nullptr;
    if (count > kMaxRaceEntries) count = kMaxRaceEntries;
    for (int i = 0; i < count; ++i) {
        void* simable = RacerSimable(i);
        if (!simable || simable == playerSimable) continue;
        void* vehicle = FindIVehicle(simable);
        if (!vehicle || !VehicleActive(vehicle) || VehicleDestroyed(vehicle) ||
            !RacerInfoAllowsTarget(simable)) {
            continue;
        }
        const Vector3* position = VehiclePosition(vehicle);
        if (!position) continue;
        const float distance = DistanceSquared(*origin, *position);
        if (distance < bestDistance) {
            bestDistance = distance;
            g_focusRacer = simable;
        }
    }
    if (g_focusRacer) DebugWrite("selected stable AI racer as pursuit focus");
    return g_focusRacer;
}

void RetargetAllCops(void* playerVehicle, void* playerSimable, void* racer) {
    void* playerAi = VehicleAI(playerVehicle);
    void* pursuit = playerAi ? AiPursuit(playerAi) : nullptr;
    void* globalTarget = pursuit ? PursuitTarget(pursuit) : nullptr;
    if (racer) {
        Acquire(globalTarget, racer);
    } else if (TargetSimable(globalTarget) == playerSimable) {
        Clear(globalTarget);
    }

    // Per-cop goals are repaired by HookSetCopGoal. The old fixed PVehicle
    // array is not used here because memory-pool expansion mods relocate it.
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
            RestoreTrackBarriers();
            g_focusRacer = nullptr;
            g_lastPlayerSirenController = nullptr;
            g_lastPlayerSirenOwner = nullptr;
            g_sirenControllerStateDumped = false;
            g_deferredSirenTickLogged = false;
            g_deferredSirenRelinkLogged = false;
            DebugWrite("police-player mode ended");
        }
        g_wasPoliceMode = false;
        return;
    }
    if (!g_wasPoliceMode) {
        g_nextRetargetAt = 0;
        SuppressTrackBarriers();
        DebugWrite("police-player mode active");
    }
    g_wasPoliceMode = true;

    const DWORD now = GetTickCount();
    if (static_cast<LONG>(g_nextRetargetAt - now) > 0) return;
    g_nextRetargetAt = now + g_retargetIntervalMs;
    void* racer = SelectStableRacer(playerVehicle);
    RetargetAllCops(playerVehicle, playerSimable, racer);
}

void* FindPlayerCarSfxContainer(void* audioState) {
    if (!audioState) return nullptr;
    for (void* candidate : g_recentCarSfxContainers) {
        if (!IsReadable(candidate, 0x3Cu)) continue;
        const auto* bytes = static_cast<const std::uint8_t*>(candidate);
        if (*reinterpret_cast<void* const*>(bytes + 0x34u) != audioState) {
            continue;
        }
        return candidate;
    }
    return nullptr;
}

bool CreateDeferredPlayerSiren(void* container, void* audioState) {
    if (!IsReadable(container, 0x3Cu) || !audioState) return false;
    auto* owner = static_cast<std::uint8_t*>(container);
    if (*reinterpret_cast<void**>(owner + 0x34u) != audioState) {
        return false;
    }

    void* cursor = *reinterpret_cast<void**>(owner + 0x24u);
    void* tail = nullptr;
    for (int i = 0; cursor && i < 64; ++i) {
        if (!IsReadable(cursor, 8u)) return false;
        if (*reinterpret_cast<void**>(cursor) ==
            reinterpret_cast<void*>(Rebase(kCarSfxSirenVtable))) {
            g_lastPlayerSirenController = cursor;
            g_lastPlayerSirenOwner = container;
            return true;
        }
        tail = cursor;
        cursor = *reinterpret_cast<void**>(
            static_cast<std::uint8_t*>(cursor) + 0x04u);
    }
    if (cursor) return false;

    void* context = *reinterpret_cast<void**>(owner + 0x0Cu);
    if (!IsReadable(context, 0x10u)) return false;
    const int ownerType = *reinterpret_cast<const int*>(
        static_cast<const std::uint8_t*>(context) + 0x0Cu);
    const int channel = *reinterpret_cast<const int*>(owner + 0x10u);

    const auto createSiren = reinterpret_cast<CreateCarSfxSirenFn>(
        Rebase(kCreateCarSfxSirenAddress));
    auto* siren = static_cast<std::uint8_t*>(createSiren(0));
    if (!IsReadable(siren, 0x40u) ||
        *reinterpret_cast<void**>(siren) !=
            reinterpret_cast<void*>(Rebase(kCarSfxSirenVtable))) {
        return false;
    }
    std::uint32_t key =
        (static_cast<std::uint32_t>(ownerType) << 5) |
        static_cast<std::uint32_t>(channel);
    key =
        (key << 7) |
        static_cast<std::uint32_t>(kCarSfxSirenComponentBit);
    *reinterpret_cast<std::uint32_t*>(siren + 0x20u) = key << 4;

    using BindFn = void(CPA_THISCALL*)(void*, void*);
    const auto bind = VirtualFunction<BindFn>(siren, kCarSfxBindSlot);
    using InitializeFn = void(CPA_THISCALL*)(void*);
    const auto initialize = VirtualFunction<InitializeFn>(siren, 7);
    if (!bind || !initialize) return false;
    bind(siren, container);

    *reinterpret_cast<void**>(siren + 0x04u) = nullptr;
    if (tail) {
        *reinterpret_cast<void**>(
            static_cast<std::uint8_t*>(tail) + 0x04u) = siren;
    } else {
        *reinterpret_cast<void**>(owner + 0x24u) = siren;
    }
    ++*reinterpret_cast<int*>(owner + 0x2Cu);

    // A component created during the normal container pass receives mixer
    // routes before Initialize(). A deferred component misses that pass.
    // Clone the controls of a live native cop siren when available, keeping
    // private storage so cleanup cannot mutate the AI cop's routes.
    const void* primaryMixer =
        reinterpret_cast<void*>(Rebase(0x00914380u));
    const void* activeMixer =
        reinterpret_cast<void*>(Rebase(0x009143C0u));
    if (IsReadable(g_lastCopSirenController, 0x14u) &&
        *reinterpret_cast<void**>(g_lastCopSirenController) ==
            reinterpret_cast<void*>(Rebase(kCarSfxSirenVtable))) {
        const auto* copSiren = static_cast<const std::uint8_t*>(
            g_lastCopSirenController);
        const void* candidatePrimary =
            *reinterpret_cast<void* const*>(copSiren + 0x0Cu);
        const void* candidateActive =
            *reinterpret_cast<void* const*>(copSiren + 0x10u);
        if (IsReadable(candidatePrimary, 0x40u)) {
            primaryMixer = candidatePrimary;
        }
        if (IsReadable(candidateActive, 0x40u)) {
            activeMixer = candidateActive;
        }
    }
    if (!IsReadable(primaryMixer, 0x40u) ||
        !IsReadable(activeMixer, 0x40u)) {
        return false;
    }
    std::memcpy(g_playerSirenPrimaryMixer, primaryMixer, 0x40u);
    std::memcpy(g_playerSirenActiveMixer, activeMixer, 0x40u);

    // The global fallback route is valid structurally, but it can still hold
    // zero gain when no native AI cop siren has been initialized yet. The
    // deferred player component owns this private copy, so make both gain
    // controls audible without changing any global or AI-cop mixer state.
    auto* activeMixerWords =
        reinterpret_cast<std::uint32_t*>(g_playerSirenActiveMixer);
    activeMixerWords[0] = 0x7FFF7FFFu;
    activeMixerWords[2] =
        (activeMixerWords[2] & 0xFFFF8000u) | 0x00007FFFu;

    *reinterpret_cast<void**>(siren + 0x0Cu) =
        g_playerSirenPrimaryMixer;
    *reinterpret_cast<void**>(siren + 0x10u) =
        g_playerSirenActiveMixer;
    initialize(siren);

    g_lastPlayerSirenController = siren;
    g_lastPlayerSirenOwner = container;
    DebugWrite("native player CARSFX_Siren created after vehicle initialization");
    return true;
}

bool EnsureDeferredPlayerSirenLinked(
    std::uint8_t* owner, std::uint8_t* siren) {
    if (!IsReadable(owner, 0x30u) || !IsReadable(siren, 8u)) {
        return false;
    }

    void* cursor = *reinterpret_cast<void**>(owner + 0x24u);
    void* tail = nullptr;
    for (int i = 0; cursor && i < 64; ++i) {
        if (!IsReadable(cursor, 8u)) return false;
        if (cursor == siren) return true;
        tail = cursor;
        cursor = *reinterpret_cast<void**>(
            static_cast<std::uint8_t*>(cursor) + 0x04u);
    }
    if (cursor) return false;

    *reinterpret_cast<void**>(siren + 0x04u) = nullptr;
    if (tail) {
        *reinterpret_cast<void**>(
            static_cast<std::uint8_t*>(tail) + 0x04u) = siren;
    } else {
        *reinterpret_cast<void**>(owner + 0x24u) = siren;
    }
    ++*reinterpret_cast<int*>(owner + 0x2Cu);
    if (!g_deferredSirenRelinkLogged) {
        DebugWrite(
            "player siren restored in finalized native CARSFX list");
        g_deferredSirenRelinkLogged = true;
    }
    return true;
}

void PrimeDeferredPlayerSiren() {
    auto* siren = static_cast<std::uint8_t*>(
        g_lastPlayerSirenController);
    auto* owner = static_cast<std::uint8_t*>(
        g_lastPlayerSirenOwner);
    if (!IsReadable(siren, 0x40u) ||
        *reinterpret_cast<void**>(siren) !=
            reinterpret_cast<void*>(Rebase(kCarSfxSirenVtable))) {
        return;
    }
    if (!EnsureDeferredPlayerSirenLinked(owner, siren)) return;

    // The component is linked into the owner's native +0x24 CARSFX list.
    // Its normal audio-frame pass therefore calls state and sound updates on
    // the correct thread. Only seed the late-created mode cache here: calling
    // those virtual methods again from the HUD tick submits the same voice
    // out of phase and makes the audio engine repeatedly replace its handle.
    *reinterpret_cast<int*>(siren + 0x38u) = g_liveSirenState;
    if (!g_deferredSirenTickLogged) {
        DebugWrite(
            "deferred player siren handed to native audio-frame updates");
        g_deferredSirenTickLogged = true;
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

    auto** components = reinterpret_cast<void**>(
        *reinterpret_cast<std::uintptr_t*>(
            Rebase(kActiveVehicleComponentsAddress)));
    const int count = *reinterpret_cast<int*>(
        Rebase(kActiveVehicleComponentCountAddress));
    if (!components || count <= 0 || count > kMaxActiveVehicleComponents ||
        !IsReadable(components, static_cast<std::size_t>(count) * sizeof(void*))) {
        return;
    }
    for (int i = 0; i < count; ++i) {
        auto* component = static_cast<std::uint8_t*>(components[i]);
        if (!IsReadable(
                component,
                kAudioComponentStateOffset + sizeof(void*))) {
            continue;
        }
        auto* body = *reinterpret_cast<std::uint8_t**>(
            component + kAudioComponentBodyOffset);
        auto* audioState = *reinterpret_cast<std::uint8_t**>(
            component + kAudioComponentStateOffset);
        if (!g_copAudioStateDumped && IsReadable(body) &&
            *reinterpret_cast<void**>(body) ==
                reinterpret_cast<void*>(Rebase(kCopVehicleStateVtable))) {
            DebugAudioState("AI CopCar", audioState);
            g_copAudioStateDumped = true;
        }
        if (!IsReadable(
                body,
                kPhysicsVehicleSimableOffset + sizeof(void*)) ||
            *reinterpret_cast<void**>(
                body + kPhysicsVehicleSimableOffset) != playerSimable) {
            continue;
        }
        if (!IsReadable(
                audioState + kPersistentAudioSirenStateOffset,
                sizeof(int))) {
            continue;
        }
        *reinterpret_cast<int*>(
            audioState + kPersistentAudioSirenStateOffset) =
            g_liveSirenState;
        if (!g_lastPlayerSirenController) {
            void* container = FindPlayerCarSfxContainer(audioState);
            if (container) {
                CreateDeferredPlayerSiren(container, audioState);
            }
        }
        PrimeDeferredPlayerSiren();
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
                IsReadable(g_lastPlayerSirenController, 0x3Cu) &&
                IsReadable(g_lastPlayerSirenOwner, 0x38u) &&
                *reinterpret_cast<void**>(g_lastPlayerSirenController) ==
                    reinterpret_cast<void*>(Rebase(kCarSfxSirenVtable));
            if (hasPlayerController) {
                // Reassert the secondary owner link after world setup in case
                // another CARSFX initialization pass cleared it.
                *reinterpret_cast<void**>(
                    static_cast<std::uint8_t*>(
                        g_lastPlayerSirenController) + 0x18u) =
                    g_lastPlayerSirenOwner;
                DebugSirenController(
                    "police player", g_lastPlayerSirenController,
                    g_lastPlayerSirenOwner);
                const auto* playerSirenBytes =
                    static_cast<const std::uint8_t*>(
                        g_lastPlayerSirenController);
                DebugSirenMixer(
                    *reinterpret_cast<void* const*>(
                        playerSirenBytes + 0x10u),
                    *reinterpret_cast<void* const*>(
                        playerSirenBytes + 0x28u));
                DebugWrite(
                    *reinterpret_cast<void**>(
                        static_cast<std::uint8_t*>(
                            g_lastPlayerSirenOwner) + 0x34u) == audioState
                        ? "player CARSFX_Siren is bound to the active audio state"
                        : "player CARSFX_Siren belongs to a different audio state");
            } else {
                DebugWrite(
                    "no native CARSFX_Siren controller was created for the player");
            }
            if (IsReadable(g_lastCopSirenController, 0x3Cu) &&
                IsReadable(g_lastCopSirenOwner, 0x38u) &&
                *reinterpret_cast<void**>(g_lastCopSirenController) ==
                    reinterpret_cast<void*>(Rebase(kCarSfxSirenVtable))) {
                DebugSirenController(
                    "AI cop", g_lastCopSirenController,
                    g_lastCopSirenOwner);
            }
            g_sirenControllerStateDumped = true;
        }
        void* vtable = *reinterpret_cast<void**>(body);
        if (vtable == reinterpret_cast<void*>(Rebase(kCopVehicleStateVtable)) &&
            !g_sirenCopBodyLogged) {
            DebugWrite("player uses the native CopCar physics body");
            g_sirenCopBodyLogged = true;
        } else if (
            vtable ==
                reinterpret_cast<void*>(Rebase(kPlayerVehicleStateVtable)) &&
            !g_sirenPlayerBodyLogged) {
            DebugWrite("player uses the native PlayerCar physics body");
            g_sirenPlayerBodyLogged = true;
        } else if (
            vtable ==
                reinterpret_cast<void*>(Rebase(kAIVehicleStateVtable)) &&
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
    g_originalHudTick(self, argument1, argument2);
}

void InjectPlayerSirenState(void* self, void* audioState) {
    if (!g_policeSirenEnabled ||
        !IsReadable(
            static_cast<std::uint8_t*>(audioState) + kAudioSirenStateOffset,
            sizeof(int)) ||
        !IsReadable(
            static_cast<std::uint8_t*>(audioState) +
                kPersistentAudioSirenStateOffset,
            sizeof(int)) ||
        !IsReadable(
            static_cast<std::uint8_t*>(self) + kPhysicsVehicleSimableOffset,
            sizeof(void*))) {
        return;
    }

    void* playerSimable = nullptr;
    if (!PolicePlayerMode(nullptr, &playerSimable)) return;
    if (*reinterpret_cast<void**>(
            static_cast<std::uint8_t*>(self) +
            kPhysicsVehicleSimableOffset) != playerSimable) {
        return;
    }
    *reinterpret_cast<int*>(
        static_cast<std::uint8_t*>(audioState) + kAudioSirenStateOffset) =
        g_liveSirenState;
    *reinterpret_cast<int*>(
        static_cast<std::uint8_t*>(audioState) +
            kPersistentAudioSirenStateOffset) =
        g_liveSirenState;
    if (!g_sirenStateAppliedLogged) {
        DebugWrite("active siren state injected into player audio frame");
        g_sirenStateAppliedLogged = true;
    }
}

void CPA_THISCALL HookPlayerVehicleState(void* self, void* audioState) {
    // Native vehicle-state functions rebuild the audio snapshot and can
    // restore sirenMode=-1. Seed the input, then commit both the transient
    // and persistent fields again after the original update.
    InjectPlayerSirenState(self, audioState);
    g_originalPlayerVehicleState(self, audioState);
    InjectPlayerSirenState(self, audioState);
    if (!g_sirenHookHitLogged) {
        DebugWrite("PlayerCar audio-state hook is receiving frames");
        g_sirenHookHitLogged = true;
    }
}

void CPA_THISCALL HookCopVehicleState(void* self, void* audioState) {
    InjectPlayerSirenState(self, audioState);
    g_originalCopVehicleState(self, audioState);
    InjectPlayerSirenState(self, audioState);
}

void CPA_THISCALL HookAIVehicleState(void* self, void* audioState) {
    InjectPlayerSirenState(self, audioState);
    g_originalAIVehicleState(self, audioState);
    InjectPlayerSirenState(self, audioState);
}

void* CPA_THISCALL HookCreateCarSfxComponent(
    void* context, int channel, int componentBit) {
    void* component =
        g_originalCreateCarSfxComponent(context, channel, componentBit);
    if (component || !g_enabled || !g_policeSirenEnabled ||
        componentBit != kCarSfxSirenComponentBit ||
        !IsReadable(context, 0x10u) ||
        *reinterpret_cast<const int*>(
            static_cast<const std::uint8_t*>(context) + 0x0Cu) != 0) {
        return component;
    }

    // CARSFX_Siren's stock descriptor is classed for AI police vehicles,
    // so the generic component factory rejects it for owner type 0. Build
    // the same native object for the player and give it the key normally
    // assigned by CreateCarSFXComponent. The caller performs the standard
    // bind, list insertion and voice initialization afterwards.
    const auto createSiren = reinterpret_cast<CreateCarSfxSirenFn>(
        Rebase(kCreateCarSfxSirenAddress));
    component = createSiren(0);
    if (!IsReadable(component, 0x24u)) return nullptr;

    const int ownerType = *reinterpret_cast<const int*>(
        static_cast<const std::uint8_t*>(context) + 0x0Cu);
    std::uint32_t key =
        (static_cast<std::uint32_t>(ownerType) << 5) |
        static_cast<std::uint32_t>(channel);
    key =
        (key << 7) | static_cast<std::uint32_t>(componentBit);
    key <<= 4;
    *reinterpret_cast<std::uint32_t*>(
        static_cast<std::uint8_t*>(component) + 0x20u) = key;
    return component;
}

void CPA_THISCALL HookInitializeCarSfxContainer(
    void* self, std::uint32_t componentMask) {
    // Let the stock initializer finish before publishing the pointer to the
    // HUD thread; the previous implementation modified this construction
    // phase and could start CARSFX on a partial vehicle graph.
    g_originalInitializeCarSfxContainer(self, componentMask);
    if (!IsReadable(self, 0x3Cu)) return;
    const LONG sequence = InterlockedIncrement(
        &g_carSfxContainerRecordIndex);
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
    if (!IsReadable(self, 0x1Cu) || !IsReadable(owner, 0x18u)) {
        return;
    }
    InterlockedIncrement(&g_carSfxSirenBindCount);

    // The stock binder deliberately leaves the secondary vehicle link null
    // for owner type 0 (the player).  The CARSFX manager uses this link to
    // activate and spatialize the controller, so a police player can have a
    // valid siren mode while the siren object remains silent.
    const int ownerType = *reinterpret_cast<const int*>(
        static_cast<const std::uint8_t*>(owner) + 0x14u);
    void* audioState = *reinterpret_cast<void**>(
        static_cast<std::uint8_t*>(owner) + 0x34u);
    const bool isPlayerAudio =
        IsReadable(audioState, 0x22Cu) &&
        *reinterpret_cast<const int*>(
            static_cast<const std::uint8_t*>(audioState) + 0x228u) == 0;
    if (ownerType == 2 && !isPlayerAudio) {
        g_lastCopSirenController = self;
        g_lastCopSirenOwner = owner;
    }
    if (!isPlayerAudio) return;
    g_lastPlayerSirenController = self;
    g_lastPlayerSirenOwner = owner;
    if (!g_enabled || !g_policeSirenEnabled) return;
    *reinterpret_cast<void**>(
        static_cast<std::uint8_t*>(self) + 0x18u) = owner;
}

void ClearLegacyPersonalTarget(void* copGoalThis) {
    if (!copGoalThis) return;
    auto* vehiclePart =
        static_cast<std::uint8_t*>(copGoalThis) - kCopGoalVehicleDelta;
    using Fn = void*(CPA_THISCALL*)(void*);
    const auto getTarget =
        VirtualFunction<Fn>(vehiclePart, kLegacyGetTargetSlot);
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
    void* racer = SelectStableRacer(playerVehicle);
    if (racer) {
        g_originalSetCopGoal(self, nullptr, racer);
    } else {
        ClearLegacyPersonalTarget(self);
    }
}

bool InstallSetCopGoalDetour() {
    auto* target = reinterpret_cast<std::uint8_t*>(Rebase(kSetCopGoalAddress));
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
        Rebase(kHudWidgetArrayVtable) + sizeof(void*));
    if (!IsReadable(slot)) {
        DebugWrite("unsupported speed.exe: HUD tick vtable mismatch");
        return false;
    }
    if (*slot != reinterpret_cast<void*>(Rebase(kHudWidgetArrayTick))) {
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

bool InstallPoliceSirenHook() {
    if (!g_policeSirenEnabled) {
        DebugWrite("player police siren disabled in INI");
        return true;
    }
    auto** slot = reinterpret_cast<void**>(
        Rebase(kPlayerVehicleStateVtable) +
        kPlayerVehicleStateUpdateSlot * sizeof(void*));
    if (!IsReadable(slot)) {
        DebugWrite(
            "unsupported speed.exe: player audio-state vtable mismatch; "
            "police siren disabled");
        return false;
    }
    const bool playerHookChained =
        *slot != reinterpret_cast<void*>(Rebase(kPlayerVehicleStateUpdate));
    if (playerHookChained && !IsExternalExecutableHook(*slot)) {
        DebugWrite(
            "unsupported speed.exe: player audio-state vtable mismatch; "
            "police siren disabled");
        return false;
    }
    DWORD oldProtect = 0;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &oldProtect)) {
        DebugWrite("failed to make player audio-state vtable writable");
        return false;
    }
    g_originalPlayerVehicleState =
        reinterpret_cast<PlayerVehicleStateFn>(*slot);
    *slot = reinterpret_cast<void*>(&HookPlayerVehicleState);
    DWORD ignored = 0;
    VirtualProtect(slot, sizeof(void*), oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), slot, sizeof(void*));
    DebugWrite(
        playerHookChained
            ? "player police siren hook chained for hot reload"
            : "player police siren audio-state hook installed");

    auto** copSlot = reinterpret_cast<void**>(
        Rebase(kCopVehicleStateVtable) +
        kPlayerVehicleStateUpdateSlot * sizeof(void*));
    if (!IsReadable(copSlot)) {
        DebugWrite(
            "unsupported speed.exe: CopCar audio-state vtable mismatch; "
            "police siren disabled for CopCar body");
        return false;
    }
    const bool copHookChained =
        *copSlot != reinterpret_cast<void*>(Rebase(kCopVehicleStateUpdate));
    if (copHookChained && !IsExternalExecutableHook(*copSlot)) {
        DebugWrite(
            "unsupported speed.exe: CopCar audio-state vtable mismatch; "
            "police siren disabled for CopCar body");
        return false;
    }
    if (!VirtualProtect(
            copSlot, sizeof(void*), PAGE_READWRITE, &oldProtect)) {
        DebugWrite("failed to make CopCar audio-state vtable writable");
        return false;
    }
    g_originalCopVehicleState =
        reinterpret_cast<PlayerVehicleStateFn>(*copSlot);
    *copSlot = reinterpret_cast<void*>(&HookCopVehicleState);
    VirtualProtect(copSlot, sizeof(void*), oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), copSlot, sizeof(void*));
    DebugWrite(
        copHookChained
            ? "CopCar police siren hook chained for hot reload"
            : "CopCar police siren audio-state hook installed");

    auto** aiSlot = reinterpret_cast<void**>(
        Rebase(kAIVehicleStateVtable) +
        kPlayerVehicleStateUpdateSlot * sizeof(void*));
    if (!IsReadable(aiSlot)) {
        DebugWrite(
            "unsupported speed.exe: AICar audio-state vtable mismatch; "
            "police siren disabled for AICar body");
        return false;
    }
    const bool aiHookChained =
        *aiSlot != reinterpret_cast<void*>(Rebase(kAIVehicleStateUpdate));
    if (aiHookChained && !IsExternalExecutableHook(*aiSlot)) {
        DebugWrite(
            "unsupported speed.exe: AICar audio-state vtable mismatch; "
            "police siren disabled for AICar body");
        return false;
    }
    if (!VirtualProtect(
            aiSlot, sizeof(void*), PAGE_READWRITE, &oldProtect)) {
        DebugWrite("failed to make AICar audio-state vtable writable");
        return false;
    }
    g_originalAIVehicleState =
        reinterpret_cast<PlayerVehicleStateFn>(*aiSlot);
    *aiSlot = reinterpret_cast<void*>(&HookAIVehicleState);
    VirtualProtect(aiSlot, sizeof(void*), oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), aiSlot, sizeof(void*));
    DebugWrite(
        aiHookChained
            ? "AICar police siren hook chained for hot reload"
            : "AICar police siren audio-state hook installed");
    return true;
}

bool InstallCarSfxSirenBindHook() {
    if (g_carSfxBindHookInstalled) return true;
    if (!g_policeSirenEnabled) return true;
    auto** slot = reinterpret_cast<void**>(
        Rebase(kCarSfxSirenVtable) + kCarSfxBindSlot * sizeof(void*));
    if (!IsReadable(slot) ||
        *slot != reinterpret_cast<void*>(Rebase(kCarSfxSirenBind))) {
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

bool InstallCarSfxComponentFactoryHook() {
    if (g_carSfxCreateHookInstalled || !g_policeSirenEnabled) return true;
    auto* target = reinterpret_cast<std::uint8_t*>(
        Rebase(kCreateCarSfxComponentAddress));
    if (!IsReadable(target, sizeof(kExpectedCreateCarSfxPrologue)) ||
        std::memcmp(
            target, kExpectedCreateCarSfxPrologue,
            sizeof(kExpectedCreateCarSfxPrologue)) != 0) {
        DebugWrite(
            "unsupported speed.exe: CARSFX component factory mismatch; "
            "player siren creation disabled");
        return false;
    }

    constexpr std::size_t stolenSize =
        sizeof(kExpectedCreateCarSfxPrologue);
    auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr, stolenSize + 5, MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE));
    if (!trampoline) {
        DebugWrite("failed to allocate CARSFX component factory trampoline");
        return false;
    }
    std::memcpy(trampoline, target, stolenSize);
    trampoline[stolenSize] = 0xE9;
    const std::int32_t jumpBack = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(target + stolenSize) -
        reinterpret_cast<std::intptr_t>(trampoline + stolenSize + 5));
    std::memcpy(
        trampoline + stolenSize + 1, &jumpBack, sizeof(jumpBack));
    g_carSfxCreateTrampoline = trampoline;
    g_originalCreateCarSfxComponent =
        reinterpret_cast<CreateCarSfxComponentFn>(trampoline);

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            target, stolenSize, PAGE_EXECUTE_READWRITE, &oldProtect)) {
        VirtualFree(trampoline, 0, MEM_RELEASE);
        DebugWrite("failed to make CARSFX component factory writable");
        return false;
    }
    target[0] = 0xE9;
    const std::int32_t jumpToHook = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(&HookCreateCarSfxComponent) -
        reinterpret_cast<std::intptr_t>(target + 5));
    std::memcpy(target + 1, &jumpToHook, sizeof(jumpToHook));
    for (std::size_t i = 5; i < stolenSize; ++i) target[i] = 0x90;
    DWORD ignored = 0;
    VirtualProtect(target, stolenSize, oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), target, stolenSize);

    g_carSfxCreateHookInstalled = true;
    DebugWrite("CARSFX player siren factory hook installed");
    return true;
}

bool InstallCarSfxContainerRecorderHook() {
    if (g_carSfxContainerHookInstalled || !g_policeSirenEnabled) return true;
    auto* target = reinterpret_cast<std::uint8_t*>(
        Rebase(kInitializeCarSfxContainerAddress));
    if (!IsReadable(target, sizeof(kExpectedInitializeCarSfxPrologue)) ||
        std::memcmp(
            target, kExpectedInitializeCarSfxPrologue,
            sizeof(kExpectedInitializeCarSfxPrologue)) != 0) {
        DebugWrite(
            "unsupported speed.exe: CARSFX container initializer mismatch; "
            "deferred player siren disabled");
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
        reinterpret_cast<std::intptr_t>(trampoline + stolenSize + 5));
    std::memcpy(
        trampoline + stolenSize + 1, &jumpBack, sizeof(jumpBack));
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
    for (std::size_t i = 5; i < stolenSize; ++i) target[i] = 0x90;
    DWORD ignored = 0;
    VirtualProtect(target, stolenSize, oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), target, stolenSize);

    g_carSfxContainerHookInstalled = true;
    DebugWrite("CARSFX container recorder hook installed");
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
    g_policeSirenEnabled = GetPrivateProfileIntA(
        "PoliceSiren", "Enabled", 1, ownIni) != 0;
    const int sirenState = GetPrivateProfileIntA(
        "PoliceSiren", "ActiveState", kDefaultSirenOn, ownIni);
    g_sirenOnState =
        sirenState < 0 || sirenState > 3
            ? kDefaultSirenOn
            : sirenState;
    g_liveSirenState = g_sirenOnState;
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
    InstallCarSfxComponentFactoryHook();
    InstallCarSfxContainerRecorderHook();
    InstallCarSfxSirenBindHook();
    Sleep(2000);
    // Wine can establish the process working directory shortly after ASI
    // loading. Reload here so relative INI/log paths use the final game CWD.
    LoadConfiguration();
    DebugWrite("initialization delay complete; configuration reloaded");
    if (!g_enabled) {
        DebugWrite("disabled in CopPlayerAlly.ini");
        return 0;
    }
    InstallCarSfxComponentFactoryHook();
    InstallCarSfxContainerRecorderHook();
    InstallCarSfxSirenBindHook();
    if (!InstallHudTickHook()) return 0;
    InstallPoliceSirenHook();
    // The HUD vtable signature above identifies the supported executable.
    // Other ASI mods may already detour the barrier functions, so requiring
    // their original first bytes would incorrectly disable interoperability.
    g_barrierFunctionsSupported =
        IsReadable(
            reinterpret_cast<void*>(Rebase(kEnableBinBarriersAddress)), 1) &&
        IsReadable(
            reinterpret_cast<void*>(Rebase(kDisableBinBarriersAddress)), 1);
    if (g_ignoreTrackBarriers && !g_barrierFunctionsSupported) {
        DebugWrite("barrier functions unavailable; track-barrier bypass disabled");
    }
    InstallSetCopGoalDetour();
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
