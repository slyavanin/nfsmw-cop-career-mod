#include <windows.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "audio/siren_math.hpp"
#include "core/code_patch.hpp"
#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "core/logger.hpp"
#include "core/settings.hpp"
#include "features/police_abilities.hpp"
#include "hooks/game_hooks.hpp"
#include "nfs/executable_profile.hpp"
#include "nfs/game_memory.hpp"
#include "nfs/pursuit.hpp"
#include "nfs/vehicle.hpp"
#include "pursuit/police_player_session.hpp"
#include "pursuit/police_pursuit_request_target.hpp"
#include "pursuit/police_unit_sound_registration.hpp"
#include "pursuit/player_attachable.hpp"
#include "pursuit/player_pursuit_ai.hpp"
#include "pursuit/pursuit_target.hpp"
#include "plugin.hpp"

namespace {

using namespace cpa::profile;
using namespace cpa::hooks;

constexpr int kPlayModeRoaming = 0;
constexpr int kPlayModeRacing = 1;
constexpr int kDefaultSirenOn = 1;
constexpr DWORD kDefaultRetargetIntervalMs = 250;
constexpr int kDefaultSpeedLimitKph = 80;
constexpr int kDefaultDetectionRangeMeters = 140;
constexpr int kDefaultDetectionFovDegrees = 120;
constexpr int kDefaultDetectionConfirmationMs = 500;
constexpr int kDefaultPursuitRequestCooldownMs = 2000;
constexpr DWORD kSpeedingTargetLostGraceMs = 1500;
constexpr float kCloseRangeDetectionMeters = 20.0f;
constexpr float kKilometersPerHourPerMeterPerSecond = 3.6f;
constexpr float kPi = 3.14159265358979323846f;
constexpr int kMaxRaceEntries = 16;
constexpr int kMaxActiveVehicleComponents = 128;
constexpr DWORD kPoliceHudPanelRefreshMs = 1500;
constexpr DWORD kPursuitJoinFailureHudMs = 2500;
constexpr DWORD kPursuitTelemetryRefreshMs = 2000;
constexpr DWORD kBustedAiStopGoalRefreshMs = 500;
constexpr int kMaximumCopManagerRosterEntries = 128;

using cpa::PlayerPursuitAiAdapter;
using cpa::PlayerAttachableAdapter;
using cpa::PolicePlayerPursuitSession;
using cpa::PolicePursuitRequestTarget;
using cpa::PoliceUnitSoundRegistration;
using PursuitTargetContext = cpa::PursuitTarget;
using cpa::Vector3;
using cpa::nfs::AiPersonalTarget;
using cpa::nfs::AiVehicleObject;
using cpa::nfs::FindIVehicle;
using cpa::nfs::FindVehicleInterface;
using cpa::nfs::IsPoliceAi;
using cpa::nfs::IsSupportedPursuit;
using cpa::nfs::GetPursuitStatus;
using cpa::nfs::PursuitCopCount;
using cpa::nfs::PursuitEvadeLevel;
using cpa::nfs::PursuitHudUnitCount;
using cpa::nfs::PursuitInCooldown;
using cpa::nfs::PursuitIsPerpBusted;
using cpa::nfs::PursuitMeterCanShowBusted;
using cpa::nfs::PursuitPerpInSight;
using cpa::nfs::PursuitStatus;
using cpa::nfs::PursuitTarget;
using cpa::nfs::PursuitTimeUntilBusted;
using cpa::nfs::RemovePursuitVehicle;
using cpa::nfs::TargetSimable;
using cpa::nfs::TargetActive;
using cpa::nfs::VehicleAbsoluteSpeed;
using cpa::nfs::VehicleActive;
using cpa::nfs::VehicleAI;
using cpa::nfs::VehicleDestroyed;
using cpa::nfs::VehicleHeading;
using cpa::nfs::VehicleName;
using cpa::nfs::VehiclePosition;
using cpa::nfs::VehiclePursuit;
using cpa::nfs::SetVehiclePoliceLights;
using cpa::nfs::SetAiRacerBustedGoal;
using cpa::nfs::CommitAiRacerBust;

void DebugWrite(const char* message);

bool g_insideMinimapTick = false;

SetCopGoalFn g_originalSetCopGoal = nullptr;
HudTickFn g_originalHudTick = nullptr;
MinimapTickFn g_originalMinimapTick = nullptr;
FindInterfaceFn g_originalFindInterface = nullptr;
BuildVehicleAudioSnapshotFn g_originalBuildVehicleAudioSnapshot = nullptr;
CarSfxBindFn g_originalCarSfxSirenBind = nullptr;
InitializeCarSfxContainerFn g_originalInitializeCarSfxContainer = nullptr;
SetSoundControlFlagFn g_originalSetSoundControlFlag = nullptr;
ScriptSpawnCopFn g_originalScriptSpawnCop = nullptr;
CopManagerUpdateFn g_originalCopManagerUpdate = nullptr;
void* g_trampoline = nullptr;
void* g_carSfxContainerTrampoline = nullptr;
void* g_setSoundControlFlagTrampoline = nullptr;
void* g_scriptSpawnCopTrampoline = nullptr;
void* g_findInterfaceTrampoline = nullptr;
void* g_copManagerUpdateTrampoline = nullptr;
void* g_copManagerCreateTaskStub = nullptr;
bool g_enabled = true;
bool g_requirePursuitRaces = true;
bool g_reworkPursuitRacesEnabled = true;
bool g_debugLog = false;
bool g_ignoreTrackBarriers = true;
bool g_policeSirenEnabled = true;
bool g_showTargetInfo = false;
bool g_debugTargetOverlay = true;
bool g_speedDetectionEnabled = true;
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
bool g_findInterfaceHookInstalled = false;
bool g_minimapHookInstalled = false;
bool g_minimapPoliceClassificationEnabled = false;
bool g_minimapNativePoliceRouteLogged = false;
bool g_copManagerUpdateHookInstalled = false;
bool g_copManagerCreateTaskHookInstalled = false;
bool g_playerPursuitAiExposedLogged = false;
bool g_playerAttachableExposedLogged = false;
bool g_playerPerpetratorSuppressedLogged = false;
bool g_playerPursuitSightSynchronizedLogged = false;
bool g_nativePursuitBoardActiveLogged = false;
bool g_soundAiRegistrationFailureLogged = false;
volatile LONG g_carSfxSirenBindCount = 0;
volatile LONG g_carSfxContainerRecordIndex = 0;
void* g_recentCarSfxContainers[256]{};
game::CarSfxSiren* g_lastPlayerSirenController = nullptr;
game::CarSfxContainer* g_lastPlayerSirenOwner = nullptr;
void* g_playerSirenSimable = nullptr;
game::MixerControls g_playerSirenPrimaryMixer{};
game::MixerControls g_playerSirenActiveMixer{};
DWORD g_nextAbilityPatchAttemptAt = 0;
unsigned g_abilityPatchAttempts = 0;
DWORD g_retargetIntervalMs = kDefaultRetargetIntervalMs;
DWORD g_nextRetargetAt = 0;
float g_speedLimitMetersPerSecond =
    kDefaultSpeedLimitKph / kKilometersPerHourPerMeterPerSecond;
float g_detectionRangeMeters =
    static_cast<float>(kDefaultDetectionRangeMeters);
float g_detectionFovCosine = 0.5f;
DWORD g_detectionConfirmationMs = kDefaultDetectionConfirmationMs;
DWORD g_pursuitRequestCooldownMs = kDefaultPursuitRequestCooldownMs;
void* g_speedingCandidate = nullptr;
DWORD g_speedingCandidateSince = 0;
DWORD g_speedingCandidateLastSeenAt = 0;
void* g_acceptedSpeedingOffender = nullptr;
bool g_enterWasDown = false;
DWORD g_nextPursuitRequestAt = 0;
DWORD g_nextSoundAiRegistrationAttemptAt = 0;
void* g_rejectedSoundAiActivity = nullptr;
void* g_rejectedSoundAiVehicle = nullptr;
void* g_rejectedSoundAiSimable = nullptr;
int g_sirenOnState = kDefaultSirenOn;
int g_liveSirenState = 0;
int g_sirenVolumePercent = 100;
int g_playerSirenBasePitchCents = 0;
int g_playerSirenPitchCents = 0;
void* g_focusRacer = nullptr;
void* g_playerAiComObject = nullptr;
void* g_attachableInterfaceHandle = nullptr;
void* g_pursuitAiInterfaceHandle = nullptr;
void* g_perpetratorInterfaceHandle = nullptr;
void* g_playerPursuitTarget = nullptr;
void* volatile g_pendingPursuitPlayerVehicle = nullptr;
void* g_playerPursuitRequestInFlightVehicle = nullptr;
PlayerPursuitAiAdapter g_playerPursuitAi{&DebugWrite};
PlayerAttachableAdapter g_playerAttachable{};
PolicePlayerPursuitSession g_policePursuitSession{};
PolicePursuitRequestTarget g_policePursuitRequestTarget{};
PoliceUnitSoundRegistration g_playerSoundAiRegistration{};
void* g_playerRegisteredPursuit = nullptr;
void* g_registeredPlayerVehicle = nullptr;
void* g_lastRegisteredPursuitTask = nullptr;
void* g_policePlayerSimable = nullptr;
void* g_policePlayerVehicle = nullptr;
PursuitTargetContext g_pursuitTargets[kMaxRaceEntries]{};
int g_pursuitTargetCount = 0;
DWORD g_nextPoliceHudPanelRefreshAt = 0;
char g_lastPoliceHudPanelText[64]{};
DWORD g_nextPursuitTelemetryAt = 0;
void* g_lastDebugTarget = nullptr;
bool g_pursuitRequestBrokerRearmedLogged = false;
bool g_pursuitRequestBrokerDeferredLogged = false;
bool g_nativePursuitJoinFailed = false;
DWORD g_pursuitJoinFailureUntil = 0;
int g_lastLoggedCopCount = -1;
int g_lastLoggedTargetCount = -1;
bool g_wasPoliceMode = false;
int g_lastModeGate = -1;
void* g_playerPoliceLightsVehicle = nullptr;
bool g_playerPoliceLightsActive = false;
void* g_bustedAiStopTarget = nullptr;
DWORD g_nextBustedAiStopGoalAt = 0;
bool g_bustedAiStopGoalLogged = false;

cpa::PoliceAbilityBinding g_abilityKeys[] = {
    {'1', VK_NUMPAD8, nullptr},
    {'2', VK_NUMPAD6, nullptr},
    {'3', VK_NUMPAD2, nullptr},
    {'4', VK_NUMPAD4, nullptr},
};

PursuitTargetContext* FindPursuitTarget(void* simable);
void* CopManager();
bool ReadCopManagerPoliceRoster(
    void* manager, void*** data, int* capacity, int* count);
bool IsVehicleInCopManagerPoliceRoster(
    void* manager, void* vehicle, int* rosterCount = nullptr);
game::ActiveVehicleAudioComponent** ActiveVehicleComponents(
    int* count);
bool IsPoliceVehicle(void* vehicle, void* ai);
void AssignCopGoal(
    void* ai, PursuitTargetContext* target);
bool PreparePolicePlayerRequest(
    void* playerVehicle, void* playerSimable);
void ReleasePolicePlayerRequestState();
void SynchronizePolicePlayerPursuit(
    void* playerVehicle, DWORD now);
bool ClearPlayerLocalOffenderPursuitLink(
    void* playerVehicle);
void SynchronizePlayerSoundAiRegistration(
    void* playerVehicle, void* playerSimable,
    bool registrationAllowed);
void Acquire(void* target, void* simable);
void Clear(void* target);
bool IsGameAudioPaused();

std::uintptr_t Rebase(std::uintptr_t preferredAddress) {
    return cpa::Rebase(preferredAddress);
}

bool IsReadable(const void* ptr, std::size_t size = sizeof(void*)) {
    return cpa::IsReadable(ptr, size);
}

void DebugWrite(const char* message) {
    cpa::WriteLog(message, g_debugLog);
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
    return cpa::VirtualFunction<Fn>(object, slot);
}

void SynchronizePlayerPursuitSight() {
    void* pursuit = g_playerRegisteredPursuit;
    if (!g_playerPursuitAi.inPursuit ||
        !g_playerPursuitAi.canSeeTarget ||
        !IsSupportedPursuit(pursuit) ||
        !IsReadable(
            pursuit,
            game::layout::PursuitPerpInSight +
                sizeof(std::uint8_t))) {
        return;
    }

    // A normal AICop contributes its perception to this aggregate byte.
    // The player uses PlayerCar physics, so the stock AIPursuit update takes
    // a special local-player branch and never contributes that observation.
    // Mirror only the positive observation produced by our speed/FOV detector;
    // when the target is lost, stock code remains free to enter cooldown.
    game::Field<std::uint8_t>(
        pursuit,
        game::layout::PursuitPerpInSight) = 1u;
    if (!g_playerPursuitSightSynchronizedLogged) {
        DebugWrite(
            "police-player target visibility synchronized with AIPursuit");
        g_playerPursuitSightSynchronizedLogged = true;
    }
}

void LogPlayerPursuitTelemetry(DWORD now) {
    if (static_cast<LONG>(
            g_nextPursuitTelemetryAt - now) > 0) {
        return;
    }
    g_nextPursuitTelemetryAt =
        now + kPursuitTelemetryRefreshMs;

    void* pursuit = g_playerRegisteredPursuit;
    int vehicles = -1;
    int participants = -1;
    int sight = -1;
    int cooldown = -1;
    int cooldownRemainingMs = -1;
    int pursuitState = -1;
    int perpBusted = -1;
    int canShowBusted = -1;
    int timeUntilBustedMs = -1;
    int managerRosterCount = -1;
    ReadCopManagerPoliceRoster(
        CopManager(), nullptr, nullptr,
        &managerRosterCount);
    const bool rosterContainsPlayer =
        IsVehicleInCopManagerPoliceRoster(
            CopManager(),
            g_registeredPlayerVehicle,
            nullptr);
    void* nativeTarget = nullptr;
    if (IsSupportedPursuit(pursuit)) {
        if (IsReadable(
                pursuit,
                game::layout::PursuitVehicleCount +
                    sizeof(int))) {
            vehicles = game::Field<int>(
                pursuit,
                game::layout::PursuitVehicleCount);
            participants = game::Field<int>(
                pursuit,
                game::layout::PursuitNativePoliceCount);
            cooldownRemainingMs = static_cast<int>(
                game::Field<float>(
                    pursuit,
                    game::layout::
                        PursuitCooldownTimeRemaining) *
                1000.0f);
            pursuitState = static_cast<int>(
                GetPursuitStatus(pursuit));
        }
        if (IsReadable(
                pursuit,
                game::layout::PursuitPerpInSight +
                    sizeof(std::uint8_t))) {
            sight = game::Field<std::uint8_t>(
                pursuit,
                game::layout::PursuitPerpInSight)
                    ? 1
                    : 0;
            cooldown =
                PursuitInCooldown(pursuit) ? 1 : 0;
            perpBusted =
                PursuitIsPerpBusted(pursuit) ? 1 : 0;
        }
        nativeTarget =
            TargetSimable(PursuitTarget(pursuit));
        canShowBusted =
            PursuitMeterCanShowBusted(pursuit) ? 1 : 0;
        timeUntilBustedMs = static_cast<int>(
            PursuitTimeUntilBusted(pursuit) * 1000.0f);
    }

    char line[384]{};
    wsprintfA(
        line,
        "pursuit memory: pursuit=%p target=%p focus=%p "
        "vehicles=%ld participants=%ld sight=%ld cooldown=%ld "
        "cooldownRemainingMs=%ld state=%ld perpBusted=%ld "
        "adapterPursuit=%ld "
        "canSee=%ld engaged=%ld bustAllowed=%ld "
        "bustTimeMs=%ld managerRoster=%ld rosterContainsPlayer=%ld "
        "minimapPass=%ld",
        pursuit, nativeTarget, g_focusRacer,
        vehicles, participants, sight, cooldown,
        cooldownRemainingMs, pursuitState, perpBusted,
        g_playerPursuitAi.inPursuit ? 1 : 0,
        g_playerPursuitAi.canSeeTarget ? 1 : 0,
        g_playerPursuitAi.withinEngagementRadius ? 1 : 0,
        canShowBusted, timeUntilBustedMs,
        managerRosterCount,
        rosterContainsPlayer ? 1 : 0,
        g_insideMinimapTick ? 1 : 0);
    DebugWrite(line);
}

void DetachPlayerFromPursuit() {
    void* pursuit = g_playerRegisteredPursuit;
    void* playerVehicle =
        IsReadable(g_registeredPlayerVehicle)
            ? g_registeredPlayerVehicle
            : g_policePlayerVehicle;
    void* playerAi =
        IsReadable(playerVehicle)
            ? VehicleAI(playerVehicle)
            : nullptr;
    if (IsSupportedPursuit(pursuit) &&
        IsReadable(playerVehicle)) {
        RemovePursuitVehicle(
            pursuit, playerVehicle);
    }
    if (IsReadable(
            playerAi,
            game::layout::VehicleAiPursuit +
                sizeof(void*)) &&
        game::Field<void*>(
            playerAi,
            game::layout::VehicleAiPursuit) == pursuit) {
        game::Field<void*>(
            playerAi,
            game::layout::VehicleAiPursuit) = nullptr;
    }
    if (g_playerPursuitTarget) {
        Clear(g_playerPursuitTarget);
    }
    g_playerRegisteredPursuit = nullptr;
    g_registeredPlayerVehicle = nullptr;
    g_policePursuitSession.Reset();
    g_nativePursuitJoinFailed = false;
    g_pursuitJoinFailureUntil = 0;
    g_playerPursuitAi.EndPursuit();
    g_playerPursuitSightSynchronizedLogged = false;
    if (pursuit) {
        DebugWrite("police player detached from AI racer pursuit");
    }
}

void Acquire(void* target, void* simable) {
    cpa::nfs::AcquireTarget(target, simable);
}

void Clear(void* target) {
    cpa::nfs::ClearTarget(target);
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

bool PolicePlayerDrivingSessionActive() {
    auto* status = RaceStatus();
    if (!status) return false;
    const int playMode = *reinterpret_cast<int*>(
        status + game::layout::RacePlayMode);
    if (playMode == kPlayModeRoaming) return true;
    return playMode == kPlayModeRacing &&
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

    void* playerSimable = gate ? nullptr : PlayerSimable();
    if (!gate && !playerSimable) gate = 4;
    void* playerVehicle =
        playerSimable ? FindIVehicle(playerSimable) : nullptr;
    if (!gate && !playerVehicle) gate = 5;
    if (!gate && !ContainsCop(VehicleName(playerVehicle))) gate = 6;

    if (gate != g_lastModeGate && g_debugLog) {
        switch (gate) {
            case 0:
                DebugWrite(
                    RaceIsActive()
                        ? "mode check: active COP player found in race"
                        : "mode check: active COP player found in FREEROAM");
                break;
            case 1: DebugWrite("mode check: plugin disabled"); break;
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

bool PoliceRaceFeaturesEnabled() {
    return RaceIsActive() &&
        (!g_requirePursuitRaces || g_reworkPursuitRacesEnabled);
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

bool IsRacerDetected(
    void* playerVehicle, const PursuitTargetContext& target) {
    const float maximumDistanceSquared =
        g_detectionRangeMeters * g_detectionRangeMeters;
    if (target.distanceToPlayerSquared > maximumDistanceSquared) {
        return false;
    }
    if (target.distanceToPlayerSquared <=
        kCloseRangeDetectionMeters * kCloseRangeDetectionMeters) {
        return true;
    }

    const Vector3* playerPosition = VehiclePosition(playerVehicle);
    const Vector3* targetPosition = VehiclePosition(target.vehicle);
    Vector3 heading{};
    if (!playerPosition || !targetPosition ||
        !VehicleHeading(playerVehicle, &heading)) {
        return false;
    }
    const float dx = targetPosition->x - playerPosition->x;
    const float dz = targetPosition->z - playerPosition->z;
    const float horizontalDistanceSquared = dx * dx + dz * dz;
    if (horizontalDistanceSquared < 0.0001f) return true;
    const float inverseDistance =
        1.0f / std::sqrt(horizontalDistanceSquared);
    const float directionDot =
        heading.x * dx * inverseDistance +
        heading.z * dz * inverseDistance;
    return directionDot >= g_detectionFovCosine;
}

void* CopManager() {
    auto** managerSlot = reinterpret_cast<void**>(
        Rebase(game::address::global::CopManager));
    if (!IsReadable(managerSlot)) return nullptr;
    void* manager = *managerSlot;
    if (!IsReadable(
            manager,
            game::layout::CopManagerPursuitRequestVehicle +
                sizeof(void*))) {
        return nullptr;
    }
    return *reinterpret_cast<void**>(manager) ==
            reinterpret_cast<void*>(
                Rebase(game::address::vtable::CopManager))
        ? manager
        : nullptr;
}

bool ReadCopManagerPoliceRoster(
    void* manager, void*** data, int* capacity, int* count) {
    if (manager != CopManager() ||
        !IsReadable(
            manager,
            game::layout::CopManagerPoliceRosterCount +
                sizeof(int))) {
        return false;
    }

    void** rosterData = game::Field<void**>(
        manager, game::layout::CopManagerPoliceRosterData);
    const int rosterCapacity = game::Field<int>(
        manager, game::layout::CopManagerPoliceRosterCapacity);
    const int rosterCount = game::Field<int>(
        manager, game::layout::CopManagerPoliceRosterCount);
    if (rosterCapacity < 0 ||
        rosterCapacity > kMaximumCopManagerRosterEntries ||
        rosterCount < 0 || rosterCount > rosterCapacity ||
        (rosterCount > 0 &&
         !IsReadable(
             rosterData,
             static_cast<std::size_t>(rosterCount) *
                 sizeof(void*)))) {
        return false;
    }

    if (data) *data = rosterData;
    if (capacity) *capacity = rosterCapacity;
    if (count) *count = rosterCount;
    return true;
}

bool IsVehicleInCopManagerPoliceRoster(
    void* manager, void* vehicle, int* rosterCount) {
    void** data = nullptr;
    int count = 0;
    if (!IsReadable(vehicle) ||
        !ReadCopManagerPoliceRoster(
            manager, &data, nullptr, &count)) {
        if (rosterCount) *rosterCount = -1;
        return false;
    }
    if (rosterCount) *rosterCount = count;
    for (int index = 0; index < count; ++index) {
        if (data[index] == vehicle) return true;
    }
    return false;
}

void LogPlayerSoundAiRegistration(
    const cpa::SoundAiRegistrationUpdate& update,
    int rosterBefore, int rosterAfter) {
    if (update.detachAttempted) {
        char line[224]{};
        wsprintfA(
            line,
            "SoundAI player unit detach: sound=%p vehicle=%p "
            "success=%ld roster=%ld->%ld",
            update.previousActivity,
            update.previousVehicle,
            update.detachSucceeded ? 1 : 0,
            rosterBefore, rosterAfter);
        DebugWrite(line);
    } else if (update.staleRegistrationForgotten) {
        char line[192]{};
        wsprintfA(
            line,
            "stale SoundAI player unit forgotten safely: "
            "sound=%p vehicle=%p",
            update.previousActivity,
            update.previousVehicle);
        DebugWrite(line);
    }

    if (update.attachAttempted) {
        char line[224]{};
        wsprintfA(
            line,
            "SoundAI player unit attach: sound=%p vehicle=%p "
            "success=%ld roster=%ld->%ld",
            update.activity, update.vehicle,
            update.attachSucceeded ? 1 : 0,
            rosterBefore, rosterAfter);
        DebugWrite(line);
    }

    if (rosterBefore >= 0 && rosterAfter >= 0 &&
        rosterBefore != rosterAfter) {
        char line[176]{};
        wsprintfA(
            line,
            "ERROR: SoundAI-only registration changed police "
            "AI roster: %ld->%ld",
            rosterBefore, rosterAfter);
        DebugWrite(line);
    }
}

void SynchronizePlayerSoundAiRegistration(
    void* playerVehicle, void* playerSimable,
    bool registrationAllowed) {
    const bool shouldRegister =
        registrationAllowed &&
        PolicePlayerDrivingSessionActive();
    const DWORD now = GetTickCount();
    void* manager = CopManager();
    void* desiredActivity =
        shouldRegister
            ? g_playerSoundAiRegistration.ResolveActivity(
                  manager)
            : nullptr;
    const bool sameRejectedIdentity =
        shouldRegister &&
        !g_playerSoundAiRegistration.IsRegistered() &&
        desiredActivity &&
        desiredActivity == g_rejectedSoundAiActivity &&
        playerVehicle == g_rejectedSoundAiVehicle &&
        playerSimable == g_rejectedSoundAiSimable;
    if (sameRejectedIdentity) {
        return;
    }
    if (shouldRegister &&
        !g_playerSoundAiRegistration.IsRegistered() &&
        static_cast<LONG>(
            g_nextSoundAiRegistrationAttemptAt - now) > 0) {
        return;
    }

    int rosterBefore = -1;
    ReadCopManagerPoliceRoster(
        manager, nullptr, nullptr, &rosterBefore);
    const auto update =
        g_playerSoundAiRegistration.Synchronize(
            manager, playerVehicle, playerSimable,
            shouldRegister);
    int rosterAfter = -1;
    ReadCopManagerPoliceRoster(
        manager, nullptr, nullptr, &rosterAfter);
    LogPlayerSoundAiRegistration(
        update, rosterBefore, rosterAfter);

    if (update.attachSucceeded) {
        g_nextSoundAiRegistrationAttemptAt = 0;
        g_rejectedSoundAiActivity = nullptr;
        g_rejectedSoundAiVehicle = nullptr;
        g_rejectedSoundAiSimable = nullptr;
        g_soundAiRegistrationFailureLogged = false;
        DebugWrite(
            "PlayerCar registered as a SoundAI police voice unit "
            "outside AICopManager AI roster");
        return;
    }
    if (!shouldRegister) {
        g_nextSoundAiRegistrationAttemptAt = 0;
        g_rejectedSoundAiActivity = nullptr;
        g_rejectedSoundAiVehicle = nullptr;
        g_rejectedSoundAiSimable = nullptr;
        g_soundAiRegistrationFailureLogged = false;
        return;
    }
    if (update.activityUnavailable) {
        g_nextSoundAiRegistrationAttemptAt = now + 1000u;
        if (!g_soundAiRegistrationFailureLogged) {
            DebugWrite(
                "SoundAI activity unavailable or vtable mismatch; "
                "player voice-unit registration will retry");
            g_soundAiRegistrationFailureLogged = true;
        }
    } else if (
        update.attachAttempted &&
        !update.attachSucceeded) {
        g_nextSoundAiRegistrationAttemptAt = 0;
        g_rejectedSoundAiActivity = update.activity;
        g_rejectedSoundAiVehicle = playerVehicle;
        g_rejectedSoundAiSimable = playerSimable;
        if (!g_soundAiRegistrationFailureLogged) {
            DebugWrite(
                "SoundAI rejected PlayerCar Attach; retry suppressed "
                "until the activity or PlayerCar identity changes");
            g_soundAiRegistrationFailureLogged = true;
        }
    }
}

bool ClearPlayerLocalOffenderPursuitLink(
    void* playerVehicle) {
    void* playerAi = VehicleAI(playerVehicle);
    if (!IsReadable(
            playerAi,
            game::layout::VehicleAiPursuit +
                sizeof(void*))) {
        return false;
    }

    // AIVehicleHuman::mPursuit is part of the local-player perpetrator path.
    // LocalPlayer interprets any task published here as a pursuit *against*
    // PlayerCar and applies the stock busted input lock. Police membership is
    // represented independently by AIPursuit::AddVehicle and the sidecar
    // IPursuitAI, so a police PlayerCar must keep this offender-only link null.
    auto& offenderPursuit = game::Field<void*>(
        playerAi,
        game::layout::VehicleAiPursuit);
    if (offenderPursuit) {
        offenderPursuit = nullptr;
        DebugWrite(
            "cleared LocalPlayer offender pursuit link; "
            "native police membership retained");
    }
    return VehiclePursuit(playerAi) == nullptr;
}

bool PreparePolicePlayerRequest(
    void* playerVehicle, void* playerSimable) {
    void* manager = CopManager();
    if (!manager || !IsReadable(playerVehicle) ||
        !IsReadable(playerSimable)) {
        return false;
    }
    if (IsVehicleInCopManagerPoliceRoster(
            manager, playerVehicle)) {
        DebugWrite(
            "unsafe PlayerCar AI-roster ownership detected; "
            "police pursuit request rejected");
        return false;
    }
    const bool firstPreparation =
        !g_policePlayerSimable;
    if (g_policePlayerSimable &&
        (g_policePlayerSimable != playerSimable ||
         g_policePlayerVehicle != playerVehicle)) {
        ReleasePolicePlayerRequestState();
    }

    // Never call AICopManager::OnAttached for PlayerCar. Although that is
    // the native path for AICopCar, it also inserts the local IVehicle into
    // mIVehicleList. The manager then runs AI ownership/activation methods
    // on it during Update, hiding the rendered car and disabling player
    // control. The pursuit-request branch consumes mPursuitRequestVehicle
    // directly and does not require roster membership.
    g_policePlayerSimable = playerSimable;
    g_policePlayerVehicle = playerVehicle;
    if (!g_policePursuitRequestTarget.BindOwner(
            playerSimable)) {
        DebugWrite(
            "failed to construct dedicated native police pursuit target");
        g_policePlayerSimable = nullptr;
        g_policePlayerVehicle = nullptr;
        return false;
    }
    g_playerPursuitTarget =
        g_policePursuitRequestTarget.Get();
    g_playerPursuitAi.pursuitTarget =
        g_playerPursuitTarget;
    if (firstPreparation) {
        DebugWrite(
            "PlayerCar prepared with dedicated native pursuit target "
            "outside AICopManager AI-owned roster");
    }
    return true;
}

void ReleasePolicePlayerRequestState() {
    // A COP* PlayerCar can be replaced without leaving police-player mode
    // (restart, car switch, world reload). Remove the old car from its native
    // pursuit, but never send PlayerCar through AICopManager::OnDetached:
    // it was intentionally never attached to the AI-owned roster.
    if (g_playerRegisteredPursuit ||
        g_registeredPlayerVehicle) {
        DetachPlayerFromPursuit();
    }
    g_policePlayerSimable = nullptr;
    g_policePlayerVehicle = nullptr;
    g_policePursuitRequestTarget.Reset();
    g_playerPursuitTarget = nullptr;
    g_playerPursuitAi.pursuitTarget = nullptr;
    g_playerRegisteredPursuit = nullptr;
    g_registeredPlayerVehicle = nullptr;
    g_policePursuitSession.Reset();
    g_nativePursuitJoinFailed = false;
    g_pursuitJoinFailureUntil = 0;
}

void SynchronizePolicePlayerPursuit(
    void* playerVehicle, DWORD now) {
    if (!ClearPlayerLocalOffenderPursuitLink(
            playerVehicle)) {
        DebugWrite(
            "failed to isolate LocalPlayer from offender pursuit state");
        return;
    }
    void* nativePursuit =
        g_registeredPlayerVehicle == playerVehicle &&
        IsSupportedPursuit(g_playerRegisteredPursuit)
            ? g_playerRegisteredPursuit
            : nullptr;

    if (g_nativePursuitJoinFailed &&
        g_policePursuitSession.IsJoining()) {
        if (g_playerPursuitTarget) {
            Clear(g_playerPursuitTarget);
        }
        g_playerPursuitAi.StartPatrol();
        g_playerRegisteredPursuit = nullptr;
        g_registeredPlayerVehicle = nullptr;
        g_policePursuitSession.FailJoin();
        g_pursuitJoinFailureUntil =
            now + kPursuitJoinFailureHudMs;
        g_nativePursuitJoinFailed = false;
        DebugWrite(
            "native police-player pursuit join failed");
        return;
    }

    // Joining an existing racer pursuit does not pass through the new-task
    // callsite. Resolve it from the selected offender after the manager's
    // stock update. Store it in the police-player session, never in
    // AIVehicleHuman::mPursuit (that field drives LocalPlayer's busted path).
    if (!IsSupportedPursuit(nativePursuit) &&
        g_policePursuitSession.IsJoining()) {
        void* targetVehicle = FindIVehicle(
            g_policePursuitSession.candidateTarget);
        void* targetAi =
            IsReadable(targetVehicle)
                ? VehicleAI(targetVehicle)
                : nullptr;
        void* targetPursuit =
            IsReadable(targetAi)
                ? VehiclePursuit(targetAi)
                : nullptr;
        if (g_playerPursuitAi.inPursuit &&
            IsSupportedPursuit(targetPursuit) &&
            TargetSimable(PursuitTarget(targetPursuit)) ==
                g_policePursuitSession.candidateTarget) {
            nativePursuit = targetPursuit;
            g_playerRegisteredPursuit = targetPursuit;
            g_registeredPlayerVehicle = playerVehicle;
            DebugWrite(
                "PlayerCar registered with existing native racer pursuit "
                "without LocalPlayer offender link");
        }
    }

    if (!IsSupportedPursuit(nativePursuit)) {
        if (g_policePursuitSession.IsActive()) {
            g_policePursuitSession.Finish();
            g_playerPursuitAi.EndPursuit();
            InterlockedCompareExchangePointer(
                &g_pendingPursuitPlayerVehicle,
                nullptr, playerVehicle);
            if (g_playerPursuitTarget) {
                Clear(g_playerPursuitTarget);
            }
            DebugWrite(
                "native police-player pursuit ended");
        } else if (
            g_policePursuitSession.IsJoining() &&
            static_cast<DWORD>(
                now -
                g_policePursuitSession.joinStartedAt) >
                4000u) {
            g_policePursuitSession.FailJoin();
            g_playerPursuitAi.StartPatrol();
            InterlockedCompareExchangePointer(
                &g_pendingPursuitPlayerVehicle,
                nullptr, playerVehicle);
            if (g_playerPursuitTarget) {
                Clear(g_playerPursuitTarget);
            }
            g_pursuitJoinFailureUntil =
                now + kPursuitJoinFailureHudMs;
            DebugWrite(
                "native police-player pursuit join timed out");
        }
        g_playerRegisteredPursuit = nullptr;
        g_registeredPlayerVehicle = nullptr;
        return;
    }

    if (!g_playerPursuitAi.inPursuit) {
        // EndPursuit is the native participant-side lifetime signal. Do not
        // keep a stale task merely because its memory still has a valid
        // AIPursuit vtable.
        g_policePursuitSession.Finish();
        g_playerRegisteredPursuit = nullptr;
        g_registeredPlayerVehicle = nullptr;
        return;
    }

    void* target =
        TargetSimable(PursuitTarget(nativePursuit));
    void* expected =
        g_policePursuitSession.IsJoining()
            ? g_policePursuitSession.candidateTarget
            : g_policePursuitSession.activeTarget;
    if (!target || (expected && target != expected)) {
        // Fail closed. A malformed request must never turn PlayerCar into
        // the offender or leave it attached to another racer's pursuit.
        RemovePursuitVehicle(nativePursuit, playerVehicle);
        g_playerPursuitAi.StartPatrol();
        if (g_playerPursuitTarget) {
            Clear(g_playerPursuitTarget);
        }
        g_playerRegisteredPursuit = nullptr;
        g_registeredPlayerVehicle = nullptr;
        g_policePursuitSession.FailJoin();
        g_pursuitJoinFailureUntil =
            now + kPursuitJoinFailureHudMs;
        DebugWrite(
            "rejected police-player pursuit with mismatched offender");
        return;
    }

    const bool firstActivation =
        !g_policePursuitSession.OwnsPursuit(nativePursuit);
    if (!g_policePursuitSession.Activate(
            nativePursuit, target)) {
        return;
    }
    g_pursuitJoinFailureUntil = 0;
    g_playerRegisteredPursuit = nativePursuit;
    g_registeredPlayerVehicle = playerVehicle;
    g_focusRacer = target;
    g_playerPursuitAi.pursuitTarget =
        PursuitTarget(nativePursuit);
    g_playerPursuitAi.targetSimable = target;
    const bool cooldown =
        PursuitInCooldown(nativePursuit);
    g_policePursuitSession.SetCooldown(cooldown);
    if (firstActivation) {
        DebugWrite(
            "PlayerCar joined native AI-racer pursuit as police");
    }
}

bool DispatchNativeCopToSpeedingRacer(
    void* playerVehicle, void* playerSimable,
    PursuitTargetContext& offender) {
    if (!PreparePolicePlayerRequest(
            playerVehicle, playerSimable)) {
        return false;
    }

    void* playerAi = VehicleAI(playerVehicle);
    if (!IsReadable(playerAi)) return false;
    if (g_policePursuitSession.IsJoining() ||
        g_policePursuitSession.IsActive() ||
        IsSupportedPursuit(g_playerRegisteredPursuit) ||
        !ClearPlayerLocalOffenderPursuitLink(playerVehicle)) {
        return false;
    }

    void* manager = CopManager();
    if (game::Field<std::uint8_t>(
            manager,
            game::layout::CopManagerNoNewPursuitsOrCops)) {
        return false;
    }
    auto& nativeRequest = game::Field<void*>(
        manager,
        game::layout::CopManagerPursuitRequestVehicle);
    if (nativeRequest &&
        nativeRequest != playerVehicle) {
        // Another native unit owns this one-frame request slot. Keep the
        // accepted offender queued and try again after the stock manager has
        // consumed it instead of overwriting another police request.
        return false;
    }

    void* nativeTarget =
        g_policePursuitRequestTarget.Get();
    if (!IsReadable(nativeTarget)) {
        return false;
    }
    g_playerPursuitAi.StartPatrol();
    g_playerPursuitAi.pursuitTarget = nativeTarget;
    g_playerPursuitAi.targetSimable = offender.simable;
    g_playerPursuitAi.targetVehicle = offender.vehicle;
    Acquire(nativeTarget, offender.simable);
    if (!TargetActive(nativeTarget) ||
        TargetSimable(nativeTarget) != offender.simable) {
        return false;
    }

    // AICopManager's request contract is intentionally two-stage:
    // IPursuitAI::PursuitRequest returns the active personal target only while
    // the unit is still idle. SetAICopPursuitGoal cannot be used here because
    // it sets inPursuit=true before the manager reads the request, causing the
    // manager to consume the slot without creating AIPursuit. Arm the native
    // AITarget and let the stock manager call StartPursuit while adding this
    // request-side PlayerCar police unit to the pursuit.
    g_playerPursuitTarget = nativeTarget;
    g_policePursuitSession.BeginJoin(
        playerVehicle, offender.simable,
        GetTickCount());
    g_nativePursuitJoinFailed = false;
    g_pursuitJoinFailureUntil = 0;
    g_pursuitRequestBrokerRearmedLogged = false;
    g_pursuitRequestBrokerDeferredLogged = false;
    InterlockedExchangePointer(
        &g_pendingPursuitPlayerVehicle,
        playerVehicle);
    nativeRequest = playerVehicle;
    char line[192]{};
    wsprintfA(
        line,
        "PlayerCar target armed for native pursuit request: "
        "vehicle=%p target=%p active=1",
        playerVehicle, offender.simable);
    DebugWrite(line);
    return true;
}

void UpdateSpeedingRacerDetection(
    void* playerVehicle, void* playerSimable, DWORD now) {
    const bool enterDown =
        (GetAsyncKeyState(VK_RETURN) & 0x8000) != 0;
    const bool enterPressed =
        enterDown && !g_enterWasDown;
    g_enterWasDown = enterDown;

    if (!g_speedDetectionEnabled ||
        IsGameAudioPaused()) {
        g_speedingCandidate = nullptr;
        g_speedingCandidateSince = 0;
        g_speedingCandidateLastSeenAt = 0;
        g_acceptedSpeedingOffender = nullptr;
        g_policePursuitSession.SelectCandidate(nullptr);
        return;
    }

    if (g_policePursuitSession.HasJoinFailed()) {
        if (static_cast<LONG>(
                g_pursuitJoinFailureUntil - now) > 0) {
            return;
        }
        g_policePursuitSession.Reset();
        g_pursuitJoinFailureUntil = 0;
    }

    if (g_policePursuitSession.IsJoining() ||
        g_policePursuitSession.IsActive() ||
        IsSupportedPursuit(g_playerRegisteredPursuit)) {
        g_speedingCandidate = nullptr;
        g_speedingCandidateSince = 0;
        g_speedingCandidateLastSeenAt = 0;
        g_acceptedSpeedingOffender = nullptr;
        return;
    }

    if (g_acceptedSpeedingOffender) {
        auto* accepted =
            FindPursuitTarget(g_acceptedSpeedingOffender);
        if (!accepted ||
            VehicleAbsoluteSpeed(accepted->vehicle) <
                g_speedLimitMetersPerSecond) {
            DebugWrite(
                "accepted speeding offender is no longer eligible");
            g_acceptedSpeedingOffender = nullptr;
        } else if (
            static_cast<LONG>(
                g_nextPursuitRequestAt - now) <= 0 &&
            DispatchNativeCopToSpeedingRacer(
                playerVehicle, playerSimable, *accepted)) {
            g_focusRacer = accepted->simable;
            g_playerPursuitAi.canSeeTarget = true;
            g_playerPursuitAi.targetSeenAt = now;
            g_nextPursuitRequestAt =
                now + g_pursuitRequestCooldownMs;
            g_acceptedSpeedingOffender = nullptr;
            g_speedingCandidate = nullptr;
            g_speedingCandidateSince = 0;
            g_speedingCandidateLastSeenAt = 0;

            const int speedKph = static_cast<int>(
                VehicleAbsoluteSpeed(accepted->vehicle) *
                    kKilometersPerHourPerMeterPerSecond +
                0.5f);
            const int distanceMeters = static_cast<int>(
                std::sqrt(
                    accepted->distanceToPlayerSquared) +
                0.5f);
            char line[224]{};
            wsprintfA(
                line,
                "ENTER accepted; native police pursuit dispatched: "
                "target=%p race=%ld speed=%ld km/h distance=%ld m "
                "unit=%p",
                accepted->simable, accepted->raceIndex + 1,
                speedKph, distanceMeters,
                playerVehicle);
            DebugWrite(line);
        }
        return;
    }

    PursuitTargetContext* best = nullptr;
    bool bestIsCurrentlyVisible = false;
    auto* tracked = FindPursuitTarget(g_speedingCandidate);
    if (tracked &&
        VehicleAbsoluteSpeed(tracked->vehicle) >=
            g_speedLimitMetersPerSecond &&
        IsRacerDetected(playerVehicle, *tracked)) {
        // Do not switch between two nearby racers every refresh. Once a
        // violation is confirmed, retain that offender while it remains
        // observable; another racer is selected only after this one is lost.
        best = tracked;
        bestIsCurrentlyVisible = true;
    } else {
        float bestDistanceSquared = 3.402823466e+38F;
        for (int i = 0; i < g_pursuitTargetCount; ++i) {
            auto& target = g_pursuitTargets[i];
            // The player may join an already active native pursuit. Only
            // reject the exact target already owned by this PlayerCar
            // session.
            const bool alreadyRegisteredTarget =
                IsSupportedPursuit(g_playerRegisteredPursuit) &&
                TargetSimable(
                    PursuitTarget(g_playerRegisteredPursuit)) ==
                        target.simable;
            if (alreadyRegisteredTarget ||
                VehicleAbsoluteSpeed(target.vehicle) <
                    g_speedLimitMetersPerSecond ||
                !IsRacerDetected(playerVehicle, target)) {
                continue;
            }
            if (target.distanceToPlayerSquared <
                bestDistanceSquared) {
                best = &target;
                bestIsCurrentlyVisible = true;
                bestDistanceSquared =
                    target.distanceToPlayerSquared;
            }
        }
    }

    if (!best) {
        if (g_speedingCandidate &&
            static_cast<DWORD>(
                now - g_speedingCandidateLastSeenAt) <
                kSpeedingTargetLostGraceMs &&
            tracked &&
            VehicleAbsoluteSpeed(tracked->vehicle) >=
                g_speedLimitMetersPerSecond) {
            // A brief FOV/range miss must not make the action prompt and
            // target label alternate. Keep the confirmed offender actionable
            // long enough for a human ENTER press.
            best = tracked;
        } else {
            g_speedingCandidate = nullptr;
            g_speedingCandidateSince = 0;
            g_speedingCandidateLastSeenAt = 0;
            g_policePursuitSession.SelectCandidate(nullptr);
            return;
        }
    }
    if (g_speedingCandidate != best->simable) {
        g_speedingCandidate = best->simable;
        g_speedingCandidateSince = now;
        g_speedingCandidateLastSeenAt = now;
        g_policePursuitSession.SelectCandidate(best->simable);
        return;
    }
    if (bestIsCurrentlyVisible) {
        g_speedingCandidateLastSeenAt = now;
    }
    if (static_cast<DWORD>(now - g_speedingCandidateSince) <
        g_detectionConfirmationMs) {
        return;
    }

    // Keep the action target stable while the prompt is visible. This also
    // makes multiple racers deterministic: ENTER always selects the nearest
    // confirmed violation currently in the player's field of view.
    g_focusRacer = best->simable;
    if (enterPressed &&
        static_cast<LONG>(
            g_nextPursuitRequestAt - now) <= 0) {
        g_acceptedSpeedingOffender = best->simable;
        DebugWrite("ENTER pressed for speeding offender");
    }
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
        target.vehicleAi = ai;
        target.pursuit =
            ai ? VehiclePursuit(ai) : nullptr;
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

bool VehicleCanBePursued(void* vehicle) {
    return FindVehicleInterface(
               vehicle,
               game::address::function::
                   GetPerpetratorInterfaceHandle) != nullptr;
}

void RefreshFreeRoamTargets(
    void* playerVehicle, void* playerSimable) {
    PursuitTargetContext refreshed[kMaxRaceEntries]{};
    int refreshedCount = 0;
    int componentCount = 0;
    auto** components =
        ActiveVehicleComponents(&componentCount);
    const Vector3* playerPosition =
        VehiclePosition(playerVehicle);
    for (int i = 0;
         components && i < componentCount &&
         refreshedCount < kMaxRaceEntries;
         ++i) {
        auto* component = components[i];
        if (!IsReadable(
                component,
                game::ActiveVehicleAudioComponent::
                    MinimumReadableSize)) {
            continue;
        }
        auto* body = component->Vehicle();
        if (!IsReadable(
                body,
                game::PhysicsVehicle::MinimumReadableSize)) {
            continue;
        }
        void* simable = body->Simable();
        if (!simable || simable == playerSimable) continue;
        bool duplicate = false;
        for (int j = 0; j < refreshedCount; ++j) {
            if (refreshed[j].simable == simable) {
                duplicate = true;
                break;
            }
        }
        if (duplicate) continue;

        void* vehicle = FindIVehicle(simable);
        if (!vehicle || !VehicleActive(vehicle) ||
            VehicleDestroyed(vehicle) ||
            ContainsCop(VehicleName(vehicle)) ||
            !VehicleCanBePursued(vehicle)) {
            continue;
        }
        auto& target = refreshed[refreshedCount];
        target.simable = simable;
        target.vehicle = vehicle;
        target.raceIndex = refreshedCount;
        target.vehicleAi = VehicleAI(vehicle);
        target.pursuit = target.vehicleAi
            ? VehiclePursuit(target.vehicleAi)
            : nullptr;
        const Vector3* position = VehiclePosition(vehicle);
        if (playerPosition && position) {
            target.distanceToPlayerSquared =
                DistanceSquared(*playerPosition, *position);
        }
        ++refreshedCount;
    }

    for (int i = 0; i < kMaxRaceEntries; ++i) {
        g_pursuitTargets[i] =
            i < refreshedCount
                ? refreshed[i]
                : PursuitTargetContext{};
    }
    g_pursuitTargetCount = refreshedCount;
    if (!FindPursuitTarget(g_focusRacer)) {
        g_focusRacer = nullptr;
    }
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
        game::layout::AiCopPursuitInterfaceDelta;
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
    (void)playerVehicle;
    void* pursuit =
        IsSupportedPursuit(g_playerRegisteredPursuit)
            ? g_playerRegisteredPursuit
            : nullptr;
    void* globalTarget = pursuit ? PursuitTarget(pursuit) : nullptr;
    if (racer) {
        Acquire(globalTarget, racer);
    } else if (TargetSimable(globalTarget) == playerSimable) {
        Clear(globalTarget);
    }
    RepairCopTargets(playerSimable);
}

bool IsExecutableProtection(DWORD protection) {
    return cpa::IsExecutableProtection(protection);
}

bool IsExternalExecutableHook(const void* address) {
    return cpa::IsExternalExecutableAddress(address);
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
            static_cast<std::uint8_t>(binding.originalKey),
            static_cast<std::uint8_t>(binding.configuredKey));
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
        instruction[1] =
            static_cast<std::uint8_t>(binding.configuredKey);
        DWORD ignored = 0;
        VirtualProtect(instruction, 2, oldProtect, &ignored);
        FlushInstructionCache(GetCurrentProcess(), instruction, 2);
    }
    g_abilityPatchesInstalled = true;
    DebugWrite("Rework Extras police ability keys patched from INI");
}

void SetPolicePlayerMinimapClassification(bool enabled) {
    if (enabled == g_minimapPoliceClassificationEnabled) return;
    g_minimapPoliceClassificationEnabled = enabled;
    DebugWrite(
        enabled
            ? "local player minimap marker styled as police"
            : "normal player minimap marker restored");
}

void ApplyPolicePlayerMinimapStyle(void* minimap) {
    if (!g_minimapPoliceClassificationEnabled ||
        !IsReadable(
            minimap,
            game::layout::HudMinimapPlayerMarkerOverlay +
                sizeof(void*))) {
        return;
    }

    std::uint32_t color = 0xFFCCCCCCu;
    if (g_policePursuitSession.IsActive() &&
        g_playerPursuitAi.inPursuit) {
        const auto cycle = game::Field<std::uint32_t>(
            minimap, game::layout::HudMinimapColorCycle);
        if (cycle <= 2u) {
            color = 0xFF0000FFu;
        } else if (cycle >= 4u && cycle <= 6u) {
            color = 0xFFA00000u;
        }
    }

    const auto setColor =
        reinterpret_cast<SetUiObjectColorFn>(
            Rebase(game::address::function::SetUiObjectColor));
    if (!cpa::IsExecutableAddress(
            reinterpret_cast<void*>(setColor))) {
        return;
    }
    constexpr std::size_t kPlayerMarkerOffsets[] = {
        game::layout::HudMinimapPlayerMarker,
        game::layout::HudMinimapPlayerMarkerOverlay,
    };
    for (const auto offset : kPlayerMarkerOffsets) {
        void* marker = game::Field<void*>(minimap, offset);
        if (IsReadable(marker)) {
            setColor(marker, color);
        }
    }
}

void ResetBustedAiStopState() {
    g_bustedAiStopTarget = nullptr;
    g_nextBustedAiStopGoalAt = 0;
    g_bustedAiStopGoalLogged = false;
}

void UpdateBustedAiRacerControl(DWORD now) {
    void* pursuit =
        g_policePursuitSession.activePursuit;
    const bool busted =
        g_policePursuitSession.IsActive() &&
        IsSupportedPursuit(pursuit) &&
        (PursuitIsPerpBusted(pursuit) ||
         GetPursuitStatus(pursuit) ==
             PursuitStatus::Busted);
    if (!busted) {
        ResetBustedAiStopState();
        return;
    }

    auto* target = FindPursuitTarget(
        g_policePursuitSession.activeTarget);
    if (!target || !IsReadable(target->simable) ||
        !IsReadable(target->vehicle)) {
        return;
    }
    if (g_bustedAiStopTarget != target->simable) {
        ResetBustedAiStopState();
        g_bustedAiStopTarget = target->simable;
    }
    if (static_cast<LONG>(
            g_nextBustedAiStopGoalAt - now) > 0) {
        return;
    }
    if (g_bustedAiStopGoalLogged) return;
    g_nextBustedAiStopGoalAt =
        now + kBustedAiStopGoalRefreshMs;

    if (CommitAiRacerBust(target->vehicle)) {
        char line[192]{};
        wsprintfA(
            line,
            "native racer arrest committed through "
            "IRacerBustState: target=%p vehicle=%p",
            target->simable, target->vehicle);
        DebugWrite(line);
        g_bustedAiStopGoalLogged = true;
        return;
    }

    // Stock racers may expose IPursuitAI instead of Rework's
    // IRacerBustState controller. Keep the native StopShort goal as a
    // compatibility fallback for those vehicles.
    void* pursuitAi = FindVehicleInterface(
        target->vehicle,
        game::address::function::
            GetPursuitAiInterfaceHandle);
    if (!IsReadable(pursuitAi) ||
        !SetAiRacerBustedGoal(
            target->simable, pursuitAi)) {
        return;
    }
    if (!g_bustedAiStopGoalLogged) {
        char line[192]{};
        wsprintfA(
            line,
            "native AIGoalStopShort assigned to busted racer: "
            "target=%p pursuitAI=%p",
            target->simable, pursuitAi);
        DebugWrite(line);
        g_bustedAiStopGoalLogged = true;
    }
}

void UpdatePlayerPoliceLights(
    void* playerVehicle, bool active) {
    if (g_playerPoliceLightsVehicle != playerVehicle) {
        if (IsReadable(g_playerPoliceLightsVehicle)) {
            SetVehiclePoliceLights(
                g_playerPoliceLightsVehicle, false);
        }
        g_playerPoliceLightsVehicle =
            IsReadable(playerVehicle) ? playerVehicle : nullptr;
        g_playerPoliceLightsActive = false;
    }
    if (!g_playerPoliceLightsVehicle ||
        g_playerPoliceLightsActive == active) {
        return;
    }
    SetVehiclePoliceLights(
        g_playerPoliceLightsVehicle, active);
    g_playerPoliceLightsActive = active;
    DebugWrite(
        active
            ? "native PlayerCar police-light channels enabled"
            : "native PlayerCar police-light channels disabled");
}

void UpdateController() {
    void* playerVehicle = nullptr;
    void* playerSimable = nullptr;
    const bool policeMode =
        PolicePlayerMode(&playerVehicle, &playerSimable);
    if (!policeMode) {
        SynchronizePlayerSoundAiRegistration(
            nullptr, nullptr, false);
        if (g_wasPoliceMode) {
            UpdatePlayerPoliceLights(
                g_playerPoliceLightsVehicle, false);
            SetPolicePlayerMinimapClassification(false);
            DetachPlayerFromPursuit();
            ReleasePolicePlayerRequestState();
            RestoreTrackBarriers();
            g_focusRacer = nullptr;
            g_speedingCandidate = nullptr;
            g_speedingCandidateSince = 0;
            g_speedingCandidateLastSeenAt = 0;
            g_acceptedSpeedingOffender = nullptr;
            g_enterWasDown = false;
            g_nextPursuitRequestAt = 0;
            g_nextPoliceHudPanelRefreshAt = 0;
            g_lastPoliceHudPanelText[0] = '\0';
            ResetBustedAiStopState();
            InterlockedExchangePointer(
                &g_pendingPursuitPlayerVehicle, nullptr);
            g_playerPursuitAi.StartPatrol();
            if (g_playerPursuitTarget) {
                Clear(g_playerPursuitTarget);
            }
            g_playerPursuitAi.pursuitTarget =
                g_playerPursuitTarget;
            g_playerAiComObject = nullptr;
            g_playerPursuitAi.comObject = nullptr;
            g_playerAttachable.Reset();
            g_sirenControllerStateDumped = false;
            DebugWrite("police-player mode ended");
        }
        g_wasPoliceMode = false;
        return;
    }
    if (g_policePlayerSimable &&
        (g_policePlayerSimable != playerSimable ||
         g_policePlayerVehicle != playerVehicle)) {
        // Keep the old COM identity exposed until both native activities have
        // detached from the outgoing PlayerCar.
        SynchronizePlayerSoundAiRegistration(
            nullptr, nullptr, false);
        ReleasePolicePlayerRequestState();
        g_playerAttachable.Reset();
        g_playerPursuitAi.comObject = nullptr;
        g_playerAiComObject = nullptr;
    }
    void* playerAiComObject =
        IsReadable(playerVehicle, sizeof(void*) * 2)
            ? *reinterpret_cast<void**>(
                  static_cast<std::uint8_t*>(playerVehicle) +
                  sizeof(void*))
            : nullptr;
    g_playerAiComObject =
        IsReadable(playerAiComObject)
            ? playerAiComObject
            : nullptr;
    g_playerPursuitAi.comObject =
        g_playerAiComObject;
    g_playerAttachable.SetComObject(
        g_playerAiComObject);
    const bool raceFeatures =
        PoliceRaceFeaturesEnabled();
    if (!g_wasPoliceMode) {
        g_nextRetargetAt = 0;
        g_nextPoliceHudPanelRefreshAt = 0;
        g_lastPoliceHudPanelText[0] = '\0';
        g_nextPursuitTelemetryAt = 0;
        g_lastDebugTarget = nullptr;
        g_speedingCandidate = nullptr;
        g_speedingCandidateSince = 0;
        g_speedingCandidateLastSeenAt = 0;
        g_acceptedSpeedingOffender = nullptr;
        g_enterWasDown = false;
        g_nextPursuitRequestAt = 0;
        InterlockedExchangePointer(
            &g_pendingPursuitPlayerVehicle, nullptr);
        if (raceFeatures) {
            SuppressTrackBarriers();
        }
        SetPolicePlayerMinimapClassification(true);
        DebugWrite("police-player mode active");
    }
    if (raceFeatures) {
        SuppressTrackBarriers();
    } else {
        RestoreTrackBarriers();
    }
    g_wasPoliceMode = true;

    const DWORD now = GetTickCount();
    const bool playerPrepared =
        PreparePolicePlayerRequest(
            playerVehicle, playerSimable);
    SynchronizePlayerSoundAiRegistration(
        playerVehicle, playerSimable,
        playerPrepared);
    SynchronizePolicePlayerPursuit(
        playerVehicle, now);
    const bool refreshDue =
        static_cast<LONG>(
            g_nextRetargetAt - now) <= 0;
    if (refreshDue) {
        g_nextRetargetAt =
            now + g_retargetIntervalMs;
        if (raceFeatures) {
            RefreshPursuitTargets(
                playerVehicle, playerSimable);
        } else {
            RefreshFreeRoamTargets(
                playerVehicle, playerSimable);
        }
    }

    UpdateSpeedingRacerDetection(
        playerVehicle, playerSimable, now);
    UpdatePlayerPoliceLights(
        playerVehicle,
        g_policePursuitSession.IsActive() &&
            g_playerPursuitAi.inPursuit);
    UpdateBustedAiRacerControl(now);
    if (!refreshDue) return;
    if (auto* focused = FindPursuitTarget(g_focusRacer)) {
        g_playerPursuitAi.canSeeTarget =
            IsRacerDetected(playerVehicle, *focused);
        if (g_playerPursuitAi.canSeeTarget) {
            g_playerPursuitAi.targetSeenAt = now;
        }
    } else {
        g_playerPursuitAi.canSeeTarget = false;
    }
    void* racer = raceFeatures
        ? SelectStableRacer(playerVehicle)
        : g_focusRacer;
    RetargetAllCops(playerVehicle, playerSimable, racer);
    SynchronizePolicePlayerPursuit(
        playerVehicle, now);
    SynchronizePlayerPursuitSight();
    LogPlayerPursuitTelemetry(now);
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
        meter = nullptr;
    }
    if (meter) {
        auto* meterInterface =
            static_cast<std::uint8_t*>(meter) +
            game::layout::HudInterface;
        if (*reinterpret_cast<void**>(meterInterface) !=
            reinterpret_cast<void*>(
                Rebase(
                    game::address::vtable::
                        BustedMeterInterface))) {
            meter = nullptr;
        }
    }

    // This passive widget is fed by the stock local-player pursuit writer.
    // In police-player mode that source is semantically wrong. Neutralize
    // it; focused-target status is displayed through GenericMessage below.
    if (meter) {
        game::Field<std::uint8_t>(meter, 0x38u) = 0;
        game::Field<std::uint32_t>(meter, 0x3Cu) = 0;
        game::Field<std::uint8_t>(meter, 0x40u) = 0;
        game::Field<std::uint8_t>(meter, 0x50u) = 0;
        game::Field<std::uint8_t>(meter, 0x51u) = 0;
    }

    void* getAway =
        HudWidget(hud, game::layout::HudGetAwayMeter);
    if (!IsReadable(getAway, 0x44u) ||
        *reinterpret_cast<void**>(getAway) !=
            reinterpret_cast<void*>(
                Rebase(
                    game::address::vtable::
                        GetAwayMeter))) {
        return;
    }
    auto* getAwayInterface =
        static_cast<std::uint8_t*>(getAway) +
        game::layout::HudInterface;
    if (*reinterpret_cast<void**>(getAwayInterface) !=
        reinterpret_cast<void*>(
            Rebase(
                game::address::vtable::
                    GetAwayMeterInterface))) {
        return;
    }
    // GetawayDistanceMeter's interface setter writes this exact byte.
    // Keep its UI-node pointers at +0x3C/+0x40 intact.
    game::Field<std::uint8_t>(getAway, 0x38u) = 0;
}

bool RequestGenericHudMessage(
    void* hud, const char* text);

bool RequestGenericHudMessage(
    void* hud, const char* text) {
    if (!text || !*text) return false;
    void* widget =
        HudWidget(hud, game::layout::HudGenericMessage);
    if (!IsReadable(
            widget,
            game::layout::HudInterface + sizeof(void*)) ||
        *reinterpret_cast<void**>(widget) !=
            reinterpret_cast<void*>(
                Rebase(game::address::vtable::GenericMessage))) {
        return false;
    }
    auto* messageInterface =
        static_cast<std::uint8_t*>(widget) +
        game::layout::HudInterface;
    if (*reinterpret_cast<void**>(messageInterface) !=
        reinterpret_cast<void*>(
            Rebase(
                game::address::vtable::
                    GenericMessageInterface))) {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(
        messageInterface);
    if (!IsReadable(table + 1) ||
        table[1] != reinterpret_cast<void*>(
                        Rebase(
                            game::address::function::
                                GenericMessageRequest))) {
        return false;
    }
    const auto request =
        reinterpret_cast<GenericMessageFn>(table[1]);
    request(
        messageInterface, text, false, 0x8AB83EDBu,
        0u, 0u, 0u);
    return true;
}

void LogFocusedTarget(const PursuitTargetContext* target) {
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
            "target: raceIndex=%ld car=%.32s simable=%p ai=%p "
            "pursuit=%p vtable=%p nativeTarget=%p "
            "assignedCops=%ld nativeCops=%ld evade=%ld%% sight=%ld",
            target->raceIndex + 1, vehicleName,
            target->simable, target->vehicleAi,
            target->pursuit,
            IsReadable(target->pursuit)
                ? *reinterpret_cast<void**>(target->pursuit)
                : nullptr,
            TargetSimable(PursuitTarget(target->pursuit)),
            target->assignedCops, target->nativeCopCount,
            static_cast<int>(target->evadeLevel * 100.0f + 0.5f),
            target->inSight ? 1 : 0);
        DebugWrite(line);
        g_lastDebugTarget = target->simable;
    }
}

bool BuildPoliceHudPanelText(
    char* text, int textCapacity,
    PursuitTargetContext** displayedTarget) {
    if (!text || textCapacity <= 0) return false;
    text[0] = '\0';

    void* targetSimable = nullptr;
    if (g_policePursuitSession.IsActive()) {
        targetSimable =
            g_policePursuitSession.activeTarget;
    } else if (g_policePursuitSession.IsJoining()) {
        targetSimable =
            g_policePursuitSession.candidateTarget;
    } else if (
        g_policePursuitSession.HasJoinFailed()) {
        targetSimable =
            g_policePursuitSession.candidateTarget;
    } else if (g_acceptedSpeedingOffender) {
        targetSimable = g_acceptedSpeedingOffender;
    } else if (g_speedingCandidate) {
        targetSimable = g_speedingCandidate;
    } else {
        targetSimable = g_focusRacer;
    }

    auto* target = FindPursuitTarget(targetSimable);
    if (displayedTarget) *displayedTarget = target;
    if (!target) return false;

    const char* vehicleName = VehicleName(target->vehicle);
    if (!vehicleName || !*vehicleName) vehicleName = "RACER";

    if (g_policePursuitSession.IsJoining()) {
        wsprintfA(
            text, "DISPATCHING TARGET %.24s",
            vehicleName);
        return true;
    }

    if (g_policePursuitSession.HasJoinFailed()) {
        lstrcpynA(
            text, "PURSUIT UNAVAILABLE",
            textCapacity);
        return true;
    }

    if (g_policePursuitSession.IsActive()) {
        void* pursuit =
            g_policePursuitSession.activePursuit;
        const int unitCount =
            IsSupportedPursuit(pursuit)
                ? PursuitCopCount(pursuit)
                : target->nativeCopCount;
        const bool cooldown =
            IsSupportedPursuit(pursuit) &&
            PursuitInCooldown(pursuit);
        const bool inSight =
            IsSupportedPursuit(pursuit)
                ? PursuitPerpInSight(pursuit)
                : target->inSight;
        const bool canBust =
            IsSupportedPursuit(pursuit) &&
            PursuitMeterCanShowBusted(pursuit);
        const bool busted =
            IsSupportedPursuit(pursuit) &&
            (PursuitIsPerpBusted(pursuit) ||
             GetPursuitStatus(pursuit) ==
                 PursuitStatus::Busted);
        float arrestProgress =
            IsSupportedPursuit(pursuit)
                ? PursuitTimeUntilBusted(pursuit)
                : target->timeUntilBusted;
        if (!std::isfinite(arrestProgress) ||
            arrestProgress < 0.0f) {
            arrestProgress = 0.0f;
        } else if (arrestProgress > 1.0f) {
            arrestProgress = 1.0f;
        }
        const int arrestPercent = static_cast<int>(
            arrestProgress * 100.0f + 0.5f);
        if (busted) {
            wsprintfA(
                text, "TARGET %.14s - BUSTED U%ld",
                vehicleName, unitCount);
        } else if (canBust) {
            wsprintfA(
                text,
                "TARGET %.12s - ARREST %ld%% U%ld",
                vehicleName, arrestPercent, unitCount);
        } else if (cooldown) {
            wsprintfA(
                text, "TARGET %.16s - SEARCH U%ld",
                vehicleName, unitCount);
        } else if (unitCount <= 0) {
            wsprintfA(
                text, "TARGET %.18s - NO UNITS",
                vehicleName);
        } else {
            wsprintfA(
                text, "TARGET %.16s - %s U%ld",
                vehicleName,
                inSight ? "PURSUED" : "EVADING",
                unitCount);
        }
        return true;
    }

    const DWORD now = GetTickCount();
    const bool promptConfirmed =
        g_acceptedSpeedingOffender ||
        (g_speedingCandidate == target->simable &&
         static_cast<DWORD>(
             now - g_speedingCandidateSince) >=
             g_detectionConfirmationMs);
    if (promptConfirmed) {
        if (g_acceptedSpeedingOffender) {
            lstrcpynA(
                text, "PURSUIT REQUEST ACCEPTED",
                textCapacity);
        } else {
            // Keep the string stable. Continuously embedding the live speed
            // made the stock message widget restart its transition on almost
            // every frame.
            wsprintfA(
                text, "SPEEDING %.20s - ENTER: PURSUE",
                vehicleName);
        }
        return true;
    }

    if (g_showTargetInfo || g_debugTargetOverlay) {
        wsprintfA(
            text, "TARGET %ld: %.24s",
            target->raceIndex + 1, vehicleName);
        return true;
    }
    return false;
}

void UpdatePoliceHudPanel(void* hud) {
    char text[64]{};
    PursuitTargetContext* target = nullptr;
    const bool hasMessage =
        BuildPoliceHudPanelText(
            text, static_cast<int>(sizeof(text)),
            &target);
    LogFocusedTarget(target);

    if (!hasMessage) {
        g_lastPoliceHudPanelText[0] = '\0';
        g_nextPoliceHudPanelRefreshAt = 0;
        return;
    }

    const DWORD now = GetTickCount();
    const bool changed =
        lstrcmpA(text, g_lastPoliceHudPanelText) != 0;
    if (!changed &&
        static_cast<LONG>(
            g_nextPoliceHudPanelRefreshAt - now) > 0) {
        return;
    }
    if (RequestGenericHudMessage(hud, text)) {
        lstrcpynA(
            g_lastPoliceHudPanelText, text,
            static_cast<int>(
                sizeof(g_lastPoliceHudPanelText)));
        g_nextPoliceHudPanelRefreshAt =
            now + kPoliceHudPanelRefreshMs;
    }
}

void UpdateNativePolicePursuitBoardModel(void* hud) {
    void* board =
        HudWidget(hud, game::layout::HudPursuitBoard);
    if (!IsReadable(board, 0xD8u) ||
        *reinterpret_cast<void**>(board) !=
            reinterpret_cast<void*>(
                Rebase(
                    game::address::vtable::
                        HudPursuitBoard))) {
        return;
    }
    auto* boardInterface =
        static_cast<std::uint8_t*>(board) +
        game::layout::HudInterface;
    if (*reinterpret_cast<void**>(boardInterface) !=
        reinterpret_cast<void*>(
            Rebase(
                game::address::vtable::
                    HudPursuitBoardInterface))) {
        return;
    }

    void* pursuit =
        g_policePursuitSession.activePursuit;
    const bool active =
        PolicePlayerMode(nullptr, nullptr) &&
        g_policePursuitSession.IsActive() &&
        IsSupportedPursuit(pursuit);
    int unitCount =
        active ? PursuitHudUnitCount(pursuit) : 0;
    if (active && unitCount < 1) unitCount = 1;

    using SetVisibleFn =
        void(CPA_THISCALL*)(void*, bool);
    using SetArrestProgressFn =
        void(CPA_THISCALL*)(void*, float, bool);
    using SetUnitCountFn =
        void(CPA_THISCALL*)(void*, int);
    const auto setVisible = VirtualFunction<SetVisibleFn>(
        boardInterface, game::slot::PursuitBoardVisible);
    const auto setArrestProgress =
        VirtualFunction<SetArrestProgressFn>(
            boardInterface,
            game::slot::PursuitBoardArrestProgress);
    const auto setUnitCount =
        VirtualFunction<SetUnitCountFn>(
            boardInterface,
            game::slot::PursuitBoardUnitCount);
    if (!setVisible || !setArrestProgress || !setUnitCount ||
        setVisible != reinterpret_cast<SetVisibleFn>(
                          Rebase(
                              game::address::function::
                                  SetPursuitBoardVisible)) ||
        setArrestProgress !=
            reinterpret_cast<SetArrestProgressFn>(
                Rebase(
                    game::address::function::
                        SetPursuitBoardArrestProgress)) ||
        setUnitCount != reinterpret_cast<SetUnitCountFn>(
                            Rebase(
                                game::address::function::
                                    SetPursuitBoardUnitCount))) {
        return;
    }

    float arrestProgress =
        active ? PursuitTimeUntilBusted(pursuit) : 0.0f;
    if (!std::isfinite(arrestProgress) ||
        arrestProgress < 0.0f) {
        arrestProgress = 0.0f;
    } else if (arrestProgress > 1.0f) {
        arrestProgress = 1.0f;
    }
    const bool busted =
        active &&
        (PursuitIsPerpBusted(pursuit) ||
         GetPursuitStatus(pursuit) ==
             PursuitStatus::Busted);

    // This is the exact model route used by speed.exe:0x6F1946..0x6F195D.
    // In particular, the normalized arrest meter belongs to board +0x40,
    // while the UNITS integer belongs to board +0x58.
    setVisible(boardInterface, active);
    setArrestProgress(
        boardInterface, arrestProgress, busted);
    setUnitCount(boardInterface, unitCount);

    if (active && !g_nativePursuitBoardActiveLogged) {
        DebugWrite(
            "native pursuit board bound to focused AI-racer pursuit");
        g_nativePursuitBoardActiveLogged = true;
    } else if (!active) {
        g_nativePursuitBoardActiveLogged = false;
    }
}

void ApplyPursuitHud(void* hud) {
    if (!PolicePlayerMode(nullptr, nullptr)) return;
    HidePlayerRelativePursuitMeter(hud);
    UpdatePoliceHudPanel(hud);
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

    return cpa::ClampSirenTimeScale((*clockSlot)->TimeScale());
}

bool UpdatePlayerSirenPitch() {
    const float timeScale = PlayerSirenTimeScale();
    const int pitchCents = cpa::CalculateSirenPitchCents(
        g_playerSirenBasePitchCents, timeScale);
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
        !PolicePlayerMode(nullptr, nullptr) ||
        g_liveSirenState == 0;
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
    // Retain the exact owner after the race ends. The results screen stops
    // regular HUD updates, but the final audio snapshot can still use this
    // identity to commit a zero siren mode instead of leaving the last
    // gameplay state latched.
    g_playerSirenSimable = playerSimable;

    // The player's siren must follow its police role, not merely the COP*
    // vehicle name. Patrol keeps the voice stopped; native AIPursuit methods
    // switch the adapter state on when the player actually joins a chase.
    g_liveSirenState =
        g_playerPursuitAi.inPursuit
            ? g_sirenOnState
            : 0;
    if (!g_sirenConfiguredStateLogged) {
        DebugWrite(
            "player siren follows native IPursuitAI pursuit state");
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
    UpdateNativePolicePursuitBoardModel(self);
    g_originalHudTick(self, argument1, argument2);
    // The stock HUD dispatcher looks up the local player's pursuit. Bind
    // the board back to the focused AI racer's pursuit after that pass too;
    // the corrected model is then consumed at the start of the next frame.
    UpdateNativePolicePursuitBoardModel(self);
    // The stock tick may switch an active race to STANDINGS and then stop
    // ticking this widget. Only detach here; new registration still goes
    // through UpdateController after the PlayerPursuitAI adapter is ready.
    if (!PolicePlayerMode(nullptr, nullptr) ||
        !PolicePlayerDrivingSessionActive()) {
        SynchronizePlayerSoundAiRegistration(
            nullptr, nullptr, false);
    }
    // A completed race can switch to STANDINGS inside the stock tick. There
    // may be no next HUD tick, so apply the new inactive state immediately.
    UpdatePlayerSirenMixer();
    // Apply after the stock tick so a local-player pursuit writer cannot
    // restore BUSTED/EVADE values during this HUD pass.
    ApplyPursuitHud(self);
}

void* CPA_THISCALL HookFindInterface(
    void* interfaceList, void* handle) {
    if (interfaceList &&
        interfaceList == g_playerAiComObject &&
        g_playerPursuitAi.comObject ==
            interfaceList) {
        if (handle == g_attachableInterfaceHandle &&
            g_playerAttachable.comObject ==
                interfaceList) {
            if (!g_playerAttachableExposedLogged) {
                DebugWrite(
                    "native game requested player IAttachable; "
                    "adapter exposed");
                g_playerAttachableExposedLogged = true;
            }
            return &g_playerAttachable;
        }
        if (handle == g_pursuitAiInterfaceHandle) {
            if (!g_playerPursuitAiExposedLogged) {
                DebugWrite(
                    "native game requested player IPursuitAI; "
                    "adapter exposed");
                g_playerPursuitAiExposedLogged = true;
            }
            return &g_playerPursuitAi;
        }
        if (handle == g_perpetratorInterfaceHandle &&
            g_wasPoliceMode) {
            if (!g_playerPerpetratorSuppressedLogged) {
                DebugWrite(
                    "player IPerpetrator suppressed in police mode");
                g_playerPerpetratorSuppressedLogged = true;
            }
            return nullptr;
        }
    }
    return g_originalFindInterface
        ? g_originalFindInterface(interfaceList, handle)
        : nullptr;
}

void AcceptNativePolicePlayerRegistration(
    void* pursuitTask, void* playerVehicle,
    bool nativeAddSucceeded) {
    if (!IsReadable(playerVehicle, sizeof(void*) * 2) ||
        !IsReadable(pursuitTask)) {
        return;
    }

    void* taskTarget =
        TargetSimable(PursuitTarget(pursuitTask));
    void* expectedTarget =
        g_policePursuitSession.IsJoining()
            ? g_policePursuitSession.candidateTarget
            : nullptr;
    char resultLine[256]{};
    wsprintfA(
        resultLine,
        "native pursuit AddVehicle result: task=%p vehicle=%p "
        "success=%ld expected=%p target=%p requestTarget=%p "
        "callback=%ld",
        pursuitTask, playerVehicle,
        nativeAddSucceeded ? 1 : 0,
        expectedTarget, taskTarget,
        TargetSimable(g_playerPursuitTarget),
        g_playerPursuitAi.inPursuit ? 1 : 0);
    DebugWrite(resultLine);

    const bool targetMatches =
        expectedTarget &&
        taskTarget == expectedTarget;
    const bool nativeCallbackCompleted =
        g_playerPursuitAi.inPursuit;
    if (!nativeAddSucceeded ||
        !targetMatches ||
        !nativeCallbackCompleted) {
        if (nativeAddSucceeded) {
            RemovePursuitVehicle(
                pursuitTask, playerVehicle);
        }
        ClearPlayerLocalOffenderPursuitLink(playerVehicle);
        g_playerRegisteredPursuit = nullptr;
        g_registeredPlayerVehicle = nullptr;
        g_playerPursuitAi.StartPatrol();
        g_nativePursuitJoinFailed = true;
        DebugWrite(
            !nativeAddSucceeded
                ? "native pursuit rejected PlayerCar AddVehicle"
                : !targetMatches
                    ? "native pursuit rejected mismatched offender target"
                    : "native pursuit did not call PlayerCar StartPursuit");
        return;
    }

    // AddVehicle plus the StartPursuit callback are the authoritative
    // police-participant registration. Keep the task in the police-player
    // session; publishing it through AIVehicleHuman::mPursuit would make
    // LocalPlayer treat its own car as the offender and lock the controls.
    if (!ClearPlayerLocalOffenderPursuitLink(
            playerVehicle)) {
        DebugWrite(
            "failed to isolate police participant from LocalPlayer pursuit");
        RemovePursuitVehicle(
            pursuitTask, playerVehicle);
        g_playerPursuitAi.StartPatrol();
        g_nativePursuitJoinFailed = true;
        return;
    }
    g_playerRegisteredPursuit = pursuitTask;
    g_registeredPlayerVehicle = playerVehicle;
    g_nativePursuitJoinFailed = false;
    if (g_lastRegisteredPursuitTask != pursuitTask) {
        g_lastRegisteredPursuitTask = pursuitTask;
        char line[224]{};
        wsprintfA(
            line,
            "police player accepted through native pursuit add path: "
            "task=%p vehicle=%p target=%p",
            pursuitTask, playerVehicle,
            TargetSimable(PursuitTarget(pursuitTask)));
        DebugWrite(line);
    }
}

void CPA_CDECL RegisterPolicePlayerWithNewPursuitTask(
    void* pursuitTask, std::uint32_t nativeAddResult) {
    // This callback runs immediately after the original task+0x78 call in the
    // new-pursuit branch at 0x43EE8F. The native call is the registration;
    // this helper only synchronizes the player-side pursuit adapter.
    void* playerVehicle =
        g_playerPursuitRequestInFlightVehicle;
    if (!IsReadable(playerVehicle, sizeof(void*) * 2)) {
        return;
    }
    AcceptNativePolicePlayerRegistration(
        pursuitTask, playerVehicle,
        nativeAddResult != 0u);
}

void CPA_THISCALL HookCopManagerUpdate(void* manager) {
    void* pending = InterlockedCompareExchangePointer(
        &g_pendingPursuitPlayerVehicle,
        nullptr, nullptr);
    const bool requestFieldReadable =
        IsReadable(
            manager,
            game::layout::CopManagerPursuitRequestVehicle +
                sizeof(void*));
    void* request = requestFieldReadable
        ? game::Field<void*>(
              manager,
              game::layout::CopManagerPursuitRequestVehicle)
        : nullptr;

    // HUD/controller updates and AICopManager run at different points of the
    // frame. The game's transient request slot may be reset between them.
    // Present our accepted request again immediately before the exact native
    // consumer executes. Never overwrite a request owned by another AI cop.
    if (pending && requestFieldReadable) {
        if (!request) {
            game::Field<void*>(
                manager,
                game::layout::
                    CopManagerPursuitRequestVehicle) = pending;
            request = pending;
            if (!g_pursuitRequestBrokerRearmedLogged) {
                DebugWrite(
                    "late pursuit broker rearmed PlayerCar request "
                    "for native AICopManager update");
                g_pursuitRequestBrokerRearmedLogged = true;
            }
        } else if (
            request != pending &&
            !g_pursuitRequestBrokerDeferredLogged) {
            DebugWrite(
                "late pursuit broker deferred PlayerCar request; "
                "native police unit owns request slot");
            g_pursuitRequestBrokerDeferredLogged = true;
        }
    }
    g_playerPursuitRequestInFlightVehicle =
        request && request == pending
            ? request
            : nullptr;
    g_originalCopManagerUpdate(manager);

    if (g_playerPursuitRequestInFlightVehicle) {
        InterlockedCompareExchangePointer(
            &g_pendingPursuitPlayerVehicle,
            nullptr,
            g_playerPursuitRequestInFlightVehicle);
    }
    g_playerPursuitRequestInFlightVehicle = nullptr;
    if (IsReadable(g_policePlayerVehicle)) {
        SynchronizePolicePlayerPursuit(
            g_policePlayerVehicle,
            GetTickCount());
    }
    SynchronizePlayerPursuitSight();
}


void CPA_THISCALL HookMinimapTick(
    void* self, void* player) {
    g_insideMinimapTick = true;

    // HudMinimap has a dedicated local-player branch which never reaches
    // the IPursuitAI police-marker path. Hide the local identity only for
    // this minimap update so the existing PlayerCar is rendered through the
    // same generic slot as an AI cop. World ownership and vehicle physics
    // remain untouched.
    auto* localIdentity = reinterpret_cast<std::uint32_t*>(
        Rebase(
            game::address::global::
                LocalPlayerMinimapIdentity));
    const bool routeAsPolice =
        g_minimapPoliceClassificationEnabled &&
        IsReadable(localIdentity, sizeof(*localIdentity)) &&
        *localIdentity != 0u;
    const std::uint32_t savedIdentity =
        routeAsPolice ? *localIdentity : 0u;
    const bool savedEngagement =
        g_playerPursuitAi.withinEngagementRadius;
    if (routeAsPolice) {
        *localIdentity = 0u;
        // Generic police markers are visible only after this native latch.
        // Patrol still renders white; active pursuit uses the stock
        // red/blue cycle through GetInPursuit().
        g_playerPursuitAi.withinEngagementRadius = true;
    }
    g_originalMinimapTick(self, player);
    if (routeAsPolice) {
        *localIdentity = savedIdentity;
        g_playerPursuitAi.withinEngagementRadius =
            savedEngagement;
        if (!g_minimapNativePoliceRouteLogged) {
            DebugWrite(
                "local minimap marker routed through native AI-cop slot");
            g_minimapNativePoliceRouteLogged = true;
        }
    } else {
        ApplyPolicePlayerMinimapStyle(self);
    }
    g_insideMinimapTick = false;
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
    void* activePlayerSimable = nullptr;
    const bool policeMode =
        PolicePlayerMode(nullptr, &activePlayerSimable);
    void* sirenOwnerSimable =
        policeMode ? activePlayerSimable : g_playerSirenSimable;
    if (!sirenOwnerSimable ||
        vehicle->Simable() != sirenOwnerSimable) {
        return built;
    }

    // Explicitly write zero after gameplay. Returning the stock snapshot
    // unchanged leaves the last non-zero siren mode alive on STANDINGS.
    snapshot->SirenMode() =
        policeMode ? g_liveSirenState : 0;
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
        game::layout::AiCopPursuitInterfaceDelta;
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
        game::layout::AiCopPursuitInterfaceDelta;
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

bool InstallMinimapTickHook() {
    if (g_minimapHookInstalled) return true;
    auto** slot = reinterpret_cast<void**>(
        Rebase(game::address::vtable::HudMinimap) +
        sizeof(void*));
    if (!IsReadable(slot) ||
        *slot != reinterpret_cast<void*>(
            Rebase(
                game::address::function::
                    HudMinimapTick))) {
        DebugWrite(
            "unsupported speed.exe: minimap tick vtable mismatch");
        return false;
    }
    DWORD oldProtect = 0;
    if (!VirtualProtect(
            slot, sizeof(void*), PAGE_READWRITE,
            &oldProtect)) {
        return false;
    }
    g_originalMinimapTick =
        reinterpret_cast<MinimapTickFn>(*slot);
    *slot = reinterpret_cast<void*>(&HookMinimapTick);
    DWORD ignored = 0;
    VirtualProtect(
        slot, sizeof(void*), oldProtect, &ignored);
    FlushInstructionCache(
        GetCurrentProcess(), slot, sizeof(void*));
    g_minimapHookInstalled = true;
    DebugWrite(
        "police-player patrol minimap hook installed");
    return true;
}

bool InstallFindInterfaceHook() {
    if (g_findInterfaceHookInstalled) return true;
    auto* target = reinterpret_cast<std::uint8_t*>(
        Rebase(
            game::address::function::FindInterface));
    constexpr std::size_t stolenSize =
        sizeof(kExpectedFindInterfacePrologue);
    if (!IsReadable(target, stolenSize) ||
        std::memcmp(
            target, kExpectedFindInterfacePrologue,
            stolenSize) != 0) {
        DebugWrite(
            "FindInterface signature mismatch; player IPursuitAI disabled");
        return false;
    }
    const auto getHandle =
        reinterpret_cast<GetInterfaceHandleFn>(
            Rebase(
                game::address::function::
                    GetPursuitAiInterfaceHandle));
    g_pursuitAiInterfaceHandle =
        getHandle ? getHandle() : nullptr;
    const auto getAttachableHandle =
        reinterpret_cast<GetInterfaceHandleFn>(
            Rebase(
                game::address::function::
                    GetAttachableInterfaceHandle));
    g_attachableInterfaceHandle =
        getAttachableHandle
            ? getAttachableHandle()
            : nullptr;
    const auto getPerpetratorHandle =
        reinterpret_cast<GetInterfaceHandleFn>(
            Rebase(
                game::address::function::
                    GetPerpetratorInterfaceHandle));
    g_perpetratorInterfaceHandle =
        getPerpetratorHandle
            ? getPerpetratorHandle()
            : nullptr;
    if (!g_pursuitAiInterfaceHandle ||
        !g_attachableInterfaceHandle ||
        !g_perpetratorInterfaceHandle) {
        DebugWrite(
            "police-player interface handle unavailable; "
            "player interface hook disabled");
        return false;
    }
    auto* trampoline =
        static_cast<std::uint8_t*>(VirtualAlloc(
            nullptr, stolenSize + 5,
            MEM_COMMIT | MEM_RESERVE,
            PAGE_EXECUTE_READWRITE));
    if (!trampoline) return false;
    std::memcpy(trampoline, target, stolenSize);
    trampoline[stolenSize] = 0xE9;
    const std::int32_t jumpBack =
        static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(
                target + stolenSize) -
            reinterpret_cast<std::intptr_t>(
                trampoline + stolenSize + 5));
    std::memcpy(
        trampoline + stolenSize + 1,
        &jumpBack, sizeof(jumpBack));
    g_findInterfaceTrampoline = trampoline;
    g_originalFindInterface =
        reinterpret_cast<FindInterfaceFn>(
            trampoline);

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            target, stolenSize,
            PAGE_EXECUTE_READWRITE,
            &oldProtect)) {
        g_originalFindInterface = nullptr;
        g_findInterfaceTrampoline = nullptr;
        VirtualFree(
            trampoline, 0, MEM_RELEASE);
        return false;
    }
    target[0] = 0xE9;
    const std::int32_t jumpToHook =
        static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(
                &HookFindInterface) -
            reinterpret_cast<std::intptr_t>(
                target + 5));
    std::memcpy(
        target + 1, &jumpToHook,
        sizeof(jumpToHook));
    for (std::size_t i = 5;
         i < stolenSize; ++i) {
        target[i] = 0x90;
    }
    DWORD ignored = 0;
    VirtualProtect(
        target, stolenSize, oldProtect,
        &ignored);
    FlushInstructionCache(
        GetCurrentProcess(), target,
        stolenSize);

    g_findInterfaceHookInstalled = true;
    DebugWrite(
        "player vehicle police-role interface adapters installed");
    return true;
}


void WriteRelativeJump(
    std::uint8_t* instruction, const void* destination) {
    cpa::WriteRelativeJump(instruction, destination);
}

bool InstallCopManagerCreateTaskHook() {
    if (g_copManagerCreateTaskHookInstalled) return true;
    auto* target = reinterpret_cast<std::uint8_t*>(
        Rebase(
            game::address::function::
                CopManagerCreatePursuitTaskVehicle));
    constexpr std::size_t patchedSize =
        sizeof(kExpectedCopManagerCreatePursuitTaskVehicle);
    if (!IsReadable(target, 8) ||
        std::memcmp(
            target,
            kExpectedCopManagerCreatePursuitTaskVehicle,
            patchedSize) != 0 ||
        target[5] != 0xFF ||
        target[6] != 0x50 ||
        target[7] != 0x78) {
        DebugWrite(
            "AICopManager pursuit creation mismatch; "
            "creation-time police-player registration disabled");
        return false;
    }

    auto* stub = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr, 48, MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE));
    if (!stub) return false;

    // Reproduce the complete native task+0x78 add call, then synchronize the
    // PlayerCar adapter. ESI is the newly created pursuit task and the broker
    // keeps the request IVehicle alive until AICopManager::Update returns.
    const std::uint8_t stubTemplate[] = {
        0x8B, 0x06,
        0x51,
        0x8B, 0xCE,
        0xFF, 0x50, 0x78,
        0x0F, 0xB6, 0xC0,
        0x50,
        0x60,
        0x8B, 0x44, 0x24, 0x20,
        0x50,
        0x56,
        0xB8, 0, 0, 0, 0,
        0xFF, 0xD0,
        0x83, 0xC4, 0x08,
        0x61,
        0x58,
        0xE9, 0, 0, 0, 0
    };
    std::memcpy(
        stub, stubTemplate, sizeof(stubTemplate));
    const auto helper = reinterpret_cast<std::uintptr_t>(
        &RegisterPolicePlayerWithNewPursuitTask);
    std::memcpy(
        stub + 20, &helper, sizeof(helper));
    WriteRelativeJump(stub + 31, target + 8);
    FlushInstructionCache(
        GetCurrentProcess(), stub,
        sizeof(stubTemplate));

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            target, patchedSize, PAGE_EXECUTE_READWRITE,
            &oldProtect)) {
        VirtualFree(stub, 0, MEM_RELEASE);
        return false;
    }
    WriteRelativeJump(target, stub);
    DWORD ignored = 0;
    VirtualProtect(
        target, patchedSize, oldProtect, &ignored);
    FlushInstructionCache(
        GetCurrentProcess(), target, patchedSize);

    g_copManagerCreateTaskStub = stub;
    g_copManagerCreateTaskHookInstalled = true;
    DebugWrite(
        "creation-time AICopManager pursuit registration installed");
    return true;
}

bool InstallCopManagerUpdateHook() {
    if (g_copManagerUpdateHookInstalled) return true;
    auto* target = reinterpret_cast<std::uint8_t*>(
        Rebase(game::address::function::UpdateCopManager));
    constexpr std::size_t stolenSize =
        sizeof(kExpectedCopManagerUpdatePrologue);
    if (!IsReadable(target, stolenSize) ||
        std::memcmp(
            target, kExpectedCopManagerUpdatePrologue,
            stolenSize) != 0) {
        DebugWrite(
            "AICopManager update signature mismatch; "
            "late pursuit broker disabled");
        return false;
    }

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
    g_copManagerUpdateTrampoline = trampoline;
    g_originalCopManagerUpdate =
        reinterpret_cast<CopManagerUpdateFn>(trampoline);

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            target, stolenSize, PAGE_EXECUTE_READWRITE,
            &oldProtect)) {
        g_originalCopManagerUpdate = nullptr;
        g_copManagerUpdateTrampoline = nullptr;
        VirtualFree(trampoline, 0, MEM_RELEASE);
        return false;
    }
    target[0] = 0xE9;
    const std::int32_t jumpToHook = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(&HookCopManagerUpdate) -
        reinterpret_cast<std::intptr_t>(target + 5));
    std::memcpy(
        target + 1, &jumpToHook, sizeof(jumpToHook));
    for (std::size_t i = 5; i < stolenSize; ++i) {
        target[i] = 0x90;
    }
    DWORD ignored = 0;
    VirtualProtect(target, stolenSize, oldProtect, &ignored);
    FlushInstructionCache(
        GetCurrentProcess(), target, stolenSize);

    g_copManagerUpdateHookInstalled = true;
    DebugWrite(
        "late AICopManager pursuit-request broker installed");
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

void LoadConfiguration() {
    const cpa::Settings settings = cpa::LoadSettings();
    g_enabled = settings.general.enabled;
    g_requirePursuitRaces = settings.general.requirePursuitRaces;
    g_debugLog = settings.general.debugLog;
    g_ignoreTrackBarriers = settings.general.ignoreTrackBarriers;
    g_showTargetInfo = settings.general.showTargetInfo;
    g_debugTargetOverlay = settings.general.debugTargetOverlay;
    g_retargetIntervalMs = settings.general.retargetIntervalMs;

    g_speedDetectionEnabled = settings.speedDetection.enabled;
    g_speedLimitMetersPerSecond =
        settings.speedDetection.speedLimitMetersPerSecond;
    g_detectionRangeMeters = settings.speedDetection.rangeMeters;
    g_detectionFovCosine = settings.speedDetection.fieldOfViewCosine;
    g_detectionConfirmationMs = settings.speedDetection.confirmationMs;
    g_pursuitRequestCooldownMs =
        settings.speedDetection.requestCooldownMs;

    g_policeSirenEnabled = settings.siren.enabled;
    g_sirenOnState = settings.siren.activeState;
    g_liveSirenState = g_sirenOnState;
    g_sirenVolumePercent = settings.siren.volumePercent;
    g_reworkPursuitRacesEnabled = settings.reworkPursuitRacesEnabled;
    for (std::size_t index = 0;
         index < settings.abilityKeys.size();
         ++index) {
        g_abilityKeys[index].configuredKey =
            settings.abilityKeys[index];
    }
}

DWORD InitializePluginWorker() {
    cpa::InitializeGameMemory(GetModuleHandleA(nullptr));
    LoadConfiguration();
    DebugWrite(kBuildId);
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
    if (!InstallFindInterfaceHook()) return 0;
    if (!InstallCopManagerUpdateHook()) return 0;
    if (!InstallCopManagerCreateTaskHook()) return 0;
    DebugWrite(
        "direct PlayerCar native police-pursuit architecture enabled");
    if (!InstallHudTickHook()) return 0;
    InstallMinimapTickHook();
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

DWORD WINAPI cpa::InitializePlugin(void*) {
    return InitializePluginWorker();
}
