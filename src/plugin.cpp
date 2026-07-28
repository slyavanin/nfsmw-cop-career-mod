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
#include "pursuit/police_bullhorn_controller.hpp"
#include "pursuit/police_player_session.hpp"
#include "pursuit/police_radio_controller.hpp"
#include "pursuit/police_pursuit_request_target.hpp"
#include "pursuit/police_unit_sound_registration.hpp"
#include "pursuit/player_attachable.hpp"
#include "pursuit/player_pursuit_ai.hpp"
#include "pursuit/pursuit_target.hpp"
#include "race/police_race_controller.hpp"
#include "plugin.hpp"

namespace {

using namespace cpa::profile;
using namespace cpa::hooks;

constexpr int kPlayModeRoaming = 0;
constexpr int kPlayModeRacing = 1;
constexpr int kDefaultSirenOn = 1;
constexpr int kNativeSirenOff = -1;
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
constexpr int kDefaultBullhornRangeMeters = 45;
constexpr DWORD kDefaultBullhornInitialDelayMs = 6000;
constexpr DWORD kDefaultBullhornRepeatIntervalMs = 15000;

using cpa::PlayerPursuitAiAdapter;
using cpa::PlayerAttachableAdapter;
using cpa::PoliceBullhornController;
using cpa::PolicePlayerPursuitSession;
using cpa::PoliceRadioController;
using cpa::PoliceRaceController;
using cpa::PoliceRaceOutcome;
using cpa::PoliceRacePursuitState;
using cpa::PoliceRaceRoster;
using cpa::PolicePursuitRequestTarget;
using cpa::PoliceUnitSoundRegistration;
using PursuitTargetContext = cpa::PursuitTarget;
using cpa::Vector3;
using cpa::nfs::PursuitStatus;
using PursuitApi = cpa::nfs::PursuitFacade;
using VehicleApi = cpa::nfs::VehicleFacade;

class CopPlayerAllyPlugin final {
public:
    static CopPlayerAllyPlugin& Instance() {
        static CopPlayerAllyPlugin instance;
        return instance;
    }

    DWORD Initialize() {
        return InitializeRuntime();
    }

private:
    CopPlayerAllyPlugin() = default;
    CopPlayerAllyPlugin(const CopPlayerAllyPlugin&) = delete;
    CopPlayerAllyPlugin& operator=(const CopPlayerAllyPlugin&) = delete;

    void DebugWrite(const char* message) {
        cpa::Logger::Write(message, debugLog_);
    }

    static void LogMessage(const char* message) {
        Instance().DebugWrite(message);
    }

    static void CPA_CDECL HookSetSoundControlFlag(
        int enabled, int flagIndex, int source) {
        Instance().OnSetSoundControlFlag(enabled, flagIndex, source);
    }

    static void CPA_THISCALL HookHudTick(
        void* self, std::uint32_t argument1,
        std::uint32_t argument2) {
        Instance().OnHudTick(self, argument1, argument2);
    }

    static void* CPA_THISCALL HookFindInterface(
        void* interfaceList, void* handle) {
        return Instance().OnFindInterface(interfaceList, handle);
    }

    static void CPA_CDECL RegisterPolicePlayerWithNewPursuitTask(
        void* pursuitTask, std::uint32_t nativeAddResult) {
        Instance().OnRegisterPolicePlayerWithNewPursuitTask(
            pursuitTask, nativeAddResult);
    }

    static void CPA_THISCALL HookCopManagerUpdate(void* manager) {
        Instance().OnCopManagerUpdate(manager);
    }

    static void CPA_THISCALL HookSoundAiSyncPursuit(void* soundAi) {
        Instance().OnSoundAiSyncPursuit(soundAi);
    }

    static void CPA_THISCALL HookMinimapTick(
        void* self, void* player) {
        Instance().OnMinimapTick(self, player);
    }

    static bool CPA_THISCALL HookBuildVehicleAudioSnapshot(
        game::ActiveVehicleAudioComponent* component,
        game::VehicleAudioSnapshot* snapshot) {
        return Instance().OnBuildVehicleAudioSnapshot(
            component, snapshot);
    }

    static void CPA_THISCALL HookInitializeCarSfxContainer(
        void* self, std::uint32_t componentMask) {
        Instance().OnInitializeCarSfxContainer(
            self, componentMask);
    }

    static void CPA_THISCALL HookCarSfxSirenBind(
        void* self, void* owner) {
        Instance().OnCarSfxSirenBind(self, owner);
    }

    static void CPA_THISCALL HookSetCopGoal(
        void* self, void* requestedTarget,
        void* requestedSimable) {
        Instance().OnSetCopGoal(
            self, requestedTarget, requestedSimable);
    }

    static void CPA_CDECL HookScriptSpawnCop(
        void* requestedElement, const char* vehicleName,
        bool inPursuit, bool roadBlock) {
        Instance().OnScriptSpawnCop(
            requestedElement, vehicleName,
            inPursuit, roadBlock);
    }

    static int CPA_CDECL HookNotifyRaceFinished(
        void* racerSimable) {
        return Instance().OnNotifyRaceFinished(
            racerSimable);
    }

    // User configuration. Gameplay code reads only these normalized values.
    bool enabled_ = true;
    bool requirePursuitRaces_ = true;
    bool reworkPursuitRacesEnabled_ = true;
    bool debugLog_ = false;
    bool ignoreTrackBarriers_ = true;
    bool policeSirenEnabled_ = true;
    bool showTargetInfo_ = false;
    bool debugTargetOverlay_ = true;
    bool speedDetectionEnabled_ = true;
    bool policeBullhornEnabled_ = true;
    DWORD retargetIntervalMs_ = kDefaultRetargetIntervalMs;
    float speedLimitMetersPerSecond_ =
        kDefaultSpeedLimitKph / kKilometersPerHourPerMeterPerSecond;
    float detectionRangeMeters_ =
        static_cast<float>(kDefaultDetectionRangeMeters);
    float detectionFovCosine_ = 0.5f;
    DWORD detectionConfirmationMs_ = kDefaultDetectionConfirmationMs;
    DWORD pursuitRequestCooldownMs_ = kDefaultPursuitRequestCooldownMs;
    int sirenOnState_ = kDefaultSirenOn;
    int sirenVolumePercent_ = 100;
    float bullhornRangeMeters_ =
        static_cast<float>(kDefaultBullhornRangeMeters);
    DWORD bullhornInitialDelayMs_ =
        kDefaultBullhornInitialDelayMs;
    DWORD bullhornRepeatIntervalMs_ =
        kDefaultBullhornRepeatIntervalMs;
    cpa::PoliceAbilityBinding abilityKeys_[4] = {
        {'1', VK_NUMPAD8, nullptr},
        {'2', VK_NUMPAD6, nullptr},
        {'3', VK_NUMPAD2, nullptr},
        {'4', VK_NUMPAD4, nullptr},
    };

    // Original functions and executable memory owned by installed hooks.
    SetCopGoalFn originalSetCopGoal_ = nullptr;
    HudTickFn originalHudTick_ = nullptr;
    MinimapTickFn originalMinimapTick_ = nullptr;
    FindInterfaceFn originalFindInterface_ = nullptr;
    BuildVehicleAudioSnapshotFn originalBuildVehicleAudioSnapshot_ = nullptr;
    CarSfxBindFn originalCarSfxSirenBind_ = nullptr;
    InitializeCarSfxContainerFn originalInitializeCarSfxContainer_ = nullptr;
    SetSoundControlFlagFn originalSetSoundControlFlag_ = nullptr;
    ScriptSpawnCopFn originalScriptSpawnCop_ = nullptr;
    NotifyRaceFinishedFn originalNotifyRaceFinished_ = nullptr;
    CopManagerUpdateFn originalCopManagerUpdate_ = nullptr;
    SoundAiSyncPursuitFn originalSoundAiSyncPursuit_ = nullptr;
    void* setCopGoalTrampoline_ = nullptr;
    void* carSfxContainerTrampoline_ = nullptr;
    void* setSoundControlFlagTrampoline_ = nullptr;
    void* scriptSpawnCopTrampoline_ = nullptr;
    void* notifyRaceFinishedTrampoline_ = nullptr;
    void* findInterfaceTrampoline_ = nullptr;
    void* copManagerUpdateTrampoline_ = nullptr;
    void* copManagerAddVehicleStub_ = nullptr;
    bool carSfxBindHookInstalled_ = false;
    bool carSfxContainerHookInstalled_ = false;
    bool finalAudioSnapshotHookInstalled_ = false;
    bool soundControlFlagHookInstalled_ = false;
    bool scriptSpawnCopHookInstalled_ = false;
    bool notifyRaceFinishedHookInstalled_ = false;
    bool findInterfaceHookInstalled_ = false;
    bool minimapHookInstalled_ = false;
    bool copManagerUpdateHookInstalled_ = false;
    bool copManagerAddVehicleHookInstalled_ = false;
    bool soundAiSyncPursuitHookInstalled_ = false;

    // World and feature lifecycle.
    bool barrierFunctionsSupported_ = false;
    bool barriersSuppressed_ = false;
    bool abilityPatchesInstalled_ = false;
    bool abilityPatchMismatchLogged_ = false;
    DWORD nextAbilityPatchAttemptAt_ = 0;
    unsigned abilityPatchAttempts_ = 0;
    bool wasPoliceMode_ = false;
    volatile LONG policeRuntimeActive_ = 0;
    // 0 while a police-player world is active, 1 after the outgoing native
    // activities have been detached. AICopManager can keep ticking after the
    // HUD has stopped during an event transition, so it owns the final,
    // post-Update cleanup fallback.
    volatile LONG worldTransitionCleanupComplete_ = 1;
    int lastModeGate_ = -1;
    bool insideMinimapTick_ = false;

    // Native siren ownership, mixers and diagnostics.
    bool sirenHookHitLogged_ = false;
    bool sirenStateAppliedLogged_ = false;
    bool sirenConfiguredStateLogged_ = false;
    bool sirenAudioComponentLogged_ = false;
    bool sirenPlayerBodyLogged_ = false;
    bool sirenCopBodyLogged_ = false;
    bool sirenAIBodyLogged_ = false;
    bool playerAudioStateDumped_ = false;
    bool copAudioStateDumped_ = false;
    bool sirenControllerStateDumped_ = false;
    bool nativeSirenBindLogged_ = false;
    bool deferredSirenCreatedLogged_ = false;
    bool playerSirenMixerMuted_ = true;
    volatile LONG carSfxSirenBindCount_ = 0;
    volatile LONG carSfxContainerRecordIndex_ = 0;
    void* recentCarSfxContainers_[256]{};
    game::CarSfxSiren* lastPlayerSirenController_ = nullptr;
    game::CarSfxContainer* lastPlayerSirenOwner_ = nullptr;
    void* playerSirenSimable_ = nullptr;
    game::SirenMixerControls playerSirenPrimaryMixer_{};
    game::SirenMixerControls playerSirenActiveMixer_{};
    int liveSirenState_ = kNativeSirenOff;
    int playerSirenBasePitchCents_ = 0;
    int playerSirenPitchCents_ = 0;

    // Player-side native police interfaces and pursuit ownership.
    void* focusRacer_ = nullptr;
    void* playerAiComObject_ = nullptr;
    void* attachableInterfaceHandle_ = nullptr;
    void* pursuitAiInterfaceHandle_ = nullptr;
    void* perpetratorInterfaceHandle_ = nullptr;
    void* playerPursuitTarget_ = nullptr;
    void* volatile pendingPursuitPlayerVehicle_ = nullptr;
    void* playerPursuitRequestInFlightVehicle_ = nullptr;
    PlayerPursuitAiAdapter playerPursuitAi_{&LogMessage};
    PlayerAttachableAdapter playerAttachable_{};
    PolicePlayerPursuitSession policePursuitSession_{};
    PoliceRaceController policeRace_{};
    PoliceBullhornController policeBullhorn_{};
    PoliceRadioController policeRadio_{};
    PolicePursuitRequestTarget policePursuitRequestTarget_{};
    PoliceUnitSoundRegistration playerSoundAiRegistration_{};
    bool playerPursuitAiExposedLogged_ = false;
    bool playerAttachableExposedLogged_ = false;
    bool playerPerpetratorSuppressedLogged_ = false;
    bool playerPursuitSightSynchronizedLogged_ = false;
    bool soundAiRegistrationFailureLogged_ = false;
    DWORD nextSoundAiRegistrationAttemptAt_ = 0;
    void* rejectedSoundAiActivity_ = nullptr;
    void* rejectedSoundAiVehicle_ = nullptr;
    void* rejectedSoundAiSimable_ = nullptr;
    void* playerRegisteredPursuit_ = nullptr;
    void* registeredPlayerVehicle_ = nullptr;
    void* lastRegisteredPursuitTask_ = nullptr;
    void* policePlayerSimable_ = nullptr;
    void* policePlayerVehicle_ = nullptr;
    PursuitTargetContext pursuitTargets_[kMaxRaceEntries]{};
    int pursuitTargetCount_ = 0;
    DWORD nextRetargetAt_ = 0;
    void* speedingCandidate_ = nullptr;
    DWORD speedingCandidateSince_ = 0;
    DWORD speedingCandidateLastSeenAt_ = 0;
    void* acceptedSpeedingOffender_ = nullptr;
    bool enterWasDown_ = false;
    DWORD nextPursuitRequestAt_ = 0;
    bool pursuitRequestBrokerRearmedLogged_ = false;
    bool pursuitRequestBrokerDeferredLogged_ = false;
    bool nativePursuitJoinFailed_ = false;
    DWORD pursuitJoinFailureUntil_ = 0;
    int lastLoggedCopCount_ = -1;
    int lastLoggedTargetCount_ = -1;
    void* playerPoliceLightsVehicle_ = nullptr;
    bool playerPoliceLightsActive_ = false;
    void* bustedAiStopTarget_ = nullptr;
    DWORD nextBustedAiStopGoalAt_ = 0;
    bool bustedAiStopGoalLogged_ = false;
    void* radioPromotionLoggedPursuit_ = nullptr;
    void* radioPromotionFailureLoggedPursuit_ = nullptr;
    void* bullhornFailureLoggedPursuit_ = nullptr;
    DWORD nextPoliceRacePursuitAt_ = 0;
    bool policeRaceResolutionInProgress_ = false;
    bool policeRaceFinishSuppressionLogged_ = false;
    void* volatile policeRaceFinishedEvent_ = nullptr;
    void* policeRaceFinishedOpponents_[kMaxRaceEntries]{};
    int policeRaceFinishedOpponentCount_ = 0;
    void* policeRaceSearchSuppressionLoggedPursuit_ = nullptr;

    // HUD and minimap presentation state.
    bool minimapPoliceClassificationEnabled_ = false;
    bool minimapPlayerMarkerStyleLogged_ = false;
    bool nativePursuitBoardActiveLogged_ = false;
    DWORD nextPoliceHudPanelRefreshAt_ = 0;
    char lastPoliceHudPanelText_[64]{};
    DWORD nextPursuitTelemetryAt_ = 0;
    void* lastDebugTarget_ = nullptr;

    std::uintptr_t Rebase(std::uintptr_t preferredAddress) {
        return cpa::GameMemory::Rebase(preferredAddress);
    }

    bool IsReadable(const void* ptr, std::size_t size = sizeof(void*)) {
        return cpa::GameMemory::IsReadable(ptr, size);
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
        const game::SirenMixerControls* mixer,
        const game::AudioVoice* voice) {
        if (!IsReadable(mixer, sizeof(*mixer))) return;
        char line[512]{};
        if (IsReadable(voice, game::AudioVoice::Size)) {
            wsprintfA(
                line,
                "player siren mixer: primary=%04lX secondary=%04lX "
                "pitch=%ld auxiliary=%04lX raw=%08lX/%08lX/%08lX "
                "voice: handle=%p primary=%08lX secondary=%08lX "
                "pitch=%ld distance=%08lX mode=%ld event=%08lX "
                "reference=%08lX auxiliary=%08lX",
                static_cast<DWORD>(mixer->PrimaryVoiceControl()),
                static_cast<DWORD>(mixer->SecondaryVoiceControl()),
                mixer->PitchCents(),
                static_cast<DWORD>(mixer->AuxiliaryVoiceControl()),
                mixer->PackedVoiceControls(),
                mixer->PackedPitchControl(),
                mixer->PackedAuxiliaryControl(), voice->Handle(),
                voice->PrimaryControl(), voice->SecondaryControl(),
                voice->Pitch(), voice->DistanceAttenuation(),
                voice->SirenMode(), voice->EventId(),
                voice->ReferenceLevel(), voice->AuxiliaryControl());
        } else {
            wsprintfA(
                line,
                "player siren mixer: primary=%04lX secondary=%04lX "
                "pitch=%ld auxiliary=%04lX raw=%08lX/%08lX/%08lX "
                "voice unavailable",
                static_cast<DWORD>(mixer->PrimaryVoiceControl()),
                static_cast<DWORD>(mixer->SecondaryVoiceControl()),
                mixer->PitchCents(),
                static_cast<DWORD>(mixer->AuxiliaryVoiceControl()),
                mixer->PackedVoiceControls(),
                mixer->PackedPitchControl(),
                mixer->PackedAuxiliaryControl());
        }
        DebugWrite(line);
    }

    template <typename Fn>
    Fn VirtualFunction(void* object, std::size_t slot) {
        return cpa::GameMemory::VirtualFunction<Fn>(object, slot);
    }

    void SynchronizePlayerPursuitSight() {
        void* pursuit = playerRegisteredPursuit_;
        if (MaintainPoliceRacePursuitChase(
                pursuit)) {
            return;
        }
        if (!playerPursuitAi_.inPursuit ||
            !playerPursuitAi_.canSeeTarget ||
            !PursuitApi::IsSupported(pursuit) ||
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
        if (!playerPursuitSightSynchronizedLogged_) {
            DebugWrite(
                "police-player target visibility synchronized with AIPursuit");
            playerPursuitSightSynchronizedLogged_ = true;
        }
    }

    bool MaintainPoliceRacePursuitChase(
        void* pursuit) {
        if (!PoliceArrestRaceActive()) {
            playerPursuitAi_.SetRacePursuitLock(false);
            return false;
        }
        if (!PursuitApi::IsSupported(pursuit)) {
            // Preserve a lock armed by the automatic dispatch while the
            // native manager is still constructing the pursuit.
            return false;
        }
        if (PursuitApi::IsPerpBusted(pursuit)) {
            playerPursuitAi_.SetRacePursuitLock(false);
            return false;
        }

        void* target = PursuitApi::TargetSimable(
            PursuitApi::Target(pursuit));
        if (!target ||
            IsPoliceRaceFinishedOpponent(target)) {
            playerPursuitAi_.SetRacePursuitLock(false);
            return false;
        }

        playerPursuitAi_.SetRacePursuitLock(true);
        const auto update =
            PursuitApi::KeepRaceTargetActive(
                pursuit);
        if (update.stateRestored &&
            policeRaceSearchSuppressionLoggedPursuit_ !=
                pursuit) {
            char line[192]{};
            wsprintfA(
                line,
                "police race search transition suppressed: "
                "pursuit=%p previousState=%ld",
                pursuit,
                static_cast<int>(
                    update.previousStatus));
            DebugWrite(line);
            policeRaceSearchSuppressionLoggedPursuit_ =
                pursuit;
        }
        policePursuitSession_.SetCooldown(false);
        return update.applied;
    }

    void LogPlayerPursuitTelemetry(DWORD now) {
        if (static_cast<LONG>(
                nextPursuitTelemetryAt_ - now) > 0) {
            return;
        }
        nextPursuitTelemetryAt_ =
            now + kPursuitTelemetryRefreshMs;

        void* pursuit = playerRegisteredPursuit_;
        int vehicles = -1;
        int participants = -1;
        int sight = -1;
        int cooldown = -1;
        int cooldownRemainingMs = -1;
        int pursuitState = -1;
        int perpBusted = -1;
        int canShowBusted = -1;
        int arrestProgressPermille = -1;
        int managerRosterCount = -1;
        ReadCopManagerPoliceRoster(
            CopManager(), nullptr, nullptr,
            &managerRosterCount);
        const bool rosterContainsPlayer =
            IsVehicleInCopManagerPoliceRoster(
                CopManager(),
                registeredPlayerVehicle_,
                nullptr);
        void* nativeTarget = nullptr;
        if (PursuitApi::IsSupported(pursuit)) {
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
                            PursuitCooldownSecondsRemaining) *
                    1000.0f);
                pursuitState = static_cast<int>(
                    PursuitApi::Status(pursuit));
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
                    PursuitApi::InCooldown(pursuit) ? 1 : 0;
                perpBusted =
                    PursuitApi::IsPerpBusted(pursuit) ? 1 : 0;
            }
            nativeTarget =
                PursuitApi::TargetSimable(PursuitApi::Target(pursuit));
            canShowBusted =
                PursuitApi::MeterCanShowBusted(pursuit) ? 1 : 0;
            arrestProgressPermille = static_cast<int>(
                PursuitApi::ArrestProgress(pursuit) * 1000.0f);
        }

        char line[384]{};
        wsprintfA(
            line,
            "pursuit memory: pursuit=%p target=%p focus=%p "
            "vehicles=%ld participants=%ld sight=%ld cooldown=%ld "
            "cooldownRemainingMs=%ld state=%ld perpBusted=%ld "
            "adapterPursuit=%ld "
            "canSee=%ld engaged=%ld bustAllowed=%ld "
            "arrestProgressPermille=%ld managerRoster=%ld "
            "rosterContainsPlayer=%ld "
            "minimapPass=%ld",
            pursuit, nativeTarget, focusRacer_,
            vehicles, participants, sight, cooldown,
            cooldownRemainingMs, pursuitState, perpBusted,
            playerPursuitAi_.inPursuit ? 1 : 0,
            playerPursuitAi_.canSeeTarget ? 1 : 0,
            playerPursuitAi_.withinEngagementRadius ? 1 : 0,
            canShowBusted, arrestProgressPermille,
            managerRosterCount,
            rosterContainsPlayer ? 1 : 0,
            insideMinimapTick_ ? 1 : 0);
        DebugWrite(line);
    }

    void DetachPlayerFromPursuit() {
        playerPursuitAi_.SetRacePursuitLock(false);
        policeRaceSearchSuppressionLoggedPursuit_ =
            nullptr;
        void* pursuit = playerRegisteredPursuit_;
        void* playerVehicle =
            IsReadable(registeredPlayerVehicle_)
                ? registeredPlayerVehicle_
                : policePlayerVehicle_;
        void* playerAi =
            IsReadable(playerVehicle)
                ? VehicleApi::Ai(playerVehicle)
                : nullptr;
        if (PursuitApi::IsSupported(pursuit) &&
            IsReadable(playerVehicle)) {
            PursuitApi::RemoveVehicle(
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
        if (playerPursuitTarget_) {
            Clear(playerPursuitTarget_);
        }
        playerRegisteredPursuit_ = nullptr;
        registeredPlayerVehicle_ = nullptr;
        policePursuitSession_.Reset();
        nativePursuitJoinFailed_ = false;
        pursuitJoinFailureUntil_ = 0;
        playerPursuitAi_.EndPursuit();
        playerPursuitSightSynchronizedLogged_ = false;
        if (pursuit) {
            DebugWrite("police player detached from AI racer pursuit");
        }
    }

    void Acquire(void* target, void* simable) {
        PursuitApi::AcquireTarget(target, simable);
    }

    void Clear(void* target) {
        PursuitApi::ClearTarget(target);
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

    void* RaceParameters() {
        auto* status = RaceStatus();
        if (!status) return nullptr;
        void* parameters = game::Field<void*>(
            status, game::layout::RaceParameters);
        return IsReadable(parameters)
            ? parameters
            : nullptr;
    }

    int CurrentRaceType() {
        void* parameters = RaceParameters();
        if (!parameters) return -1;
        const auto getRaceType =
            reinterpret_cast<GetRaceTypeFn>(
                Rebase(
                    game::address::function::
                        GetRaceType));
        if (!cpa::GameMemory::IsExecutableAddress(
                reinterpret_cast<void*>(getRaceType))) {
            return -1;
        }
        return getRaceType(parameters);
    }

    bool PoliceArrestRaceActive() {
        return RaceIsActive() &&
            PoliceRaceController::SupportsMode(
                CurrentRaceType());
    }

    bool PolicePlayerDrivingSessionActive() {
        auto* status = RaceStatus();
        if (!status ||
            status[game::layout::RaceIsLoading] != 0) {
            return false;
        }
        const int playMode = *reinterpret_cast<int*>(
            status + game::layout::RacePlayMode);
        if (playMode == kPlayModeRoaming) {
            // Selecting an event fills mRaceParms and reserves GRacerInfo
            // before mIsLoading or mPlayMode change. Treat that pre-race phase
            // as a world boundary; publishing PlayerCar activities there keeps
            // the Free Roam world alive and stalls the transition.
            const int racerCount = game::Field<int>(
                status, game::layout::RaceCount);
            return racerCount == 0 &&
                game::Field<void*>(
                    status,
                    game::layout::RaceParameters) == nullptr;
        }
        return playMode == kPlayModeRacing &&
            status[game::layout::RaceActivelyRacing] != 0;
    }

    bool PoliceRuntimeHooksActive() {
        return InterlockedCompareExchange(
                   &policeRuntimeActive_, 0L, 0L) != 0 &&
            PolicePlayerDrivingSessionActive();
    }

    void CancelOutgoingPolicePlayerPursuitRequest(
        void* manager) {
        void* pending = InterlockedExchangePointer(
            &pendingPursuitPlayerVehicle_, nullptr);
        void* inFlight =
            playerPursuitRequestInFlightVehicle_;
        playerPursuitRequestInFlightVehicle_ = nullptr;

        if (!IsReadable(
                manager,
                game::layout::CopManagerPursuitRequestVehicle +
                    sizeof(void*))) {
            return;
        }

        auto& request = game::Field<void*>(
            manager,
            game::layout::CopManagerPursuitRequestVehicle);
        const bool requestBelongsToPlayer =
            request &&
            ((pending && request == pending) ||
             (inFlight && request == inFlight) ||
             (policePlayerVehicle_ &&
              request == policePlayerVehicle_) ||
             (registeredPlayerVehicle_ &&
              request == registeredPlayerVehicle_));
        if (requestBelongsToPlayer) {
            request = nullptr;
            DebugWrite(
                "cancelled outgoing PlayerCar pursuit request "
                "before world transition");
        }
    }

    void CompletePoliceWorldTransitionCleanup() {
        if (InterlockedCompareExchange(
                &worldTransitionCleanupComplete_,
                1L, 0L) != 0) {
            return;
        }

        const bool hadSoundRegistration =
            playerSoundAiRegistration_.IsRegistered();
        const bool hadPursuitRegistration =
            playerRegisteredPursuit_ ||
            registeredPlayerVehicle_;

        // This method is called only after the stock AICopManager::Update has
        // returned. Mutating SoundAI's attachment/voice-actor containers while
        // that update is walking them can invalidate its iterator and crash.
        SynchronizePlayerSoundAiRegistration(
            nullptr, nullptr, false);
        if (hadPursuitRegistration) {
            DetachPlayerFromPursuit();
        }

        policeRadio_.Clear();
        policeBullhorn_.Clear();
        if (hadSoundRegistration ||
            hadPursuitRegistration) {
            DebugWrite(
                "police-player native activities detached "
                "after AICopManager world-transition update");
        }
    }

    void SuppressTrackBarriers() {
        if (!ignoreTrackBarriers_ || !barrierFunctionsSupported_ ||
            barriersSuppressed_) {
            return;
        }
        void* status = RaceStatus();
        if (!status) return;
        const auto disable = reinterpret_cast<BarrierFn>(
            Rebase(game::address::function::DisableTrackBarriers));
        disable(status);
        barriersSuppressed_ = true;
        DebugWrite("race barriers disabled for police-player mode");
    }

    void RestoreTrackBarriers() {
        if (!barriersSuppressed_) return;
        void* status = RaceStatus();
        if (status && barrierFunctionsSupported_) {
            const auto enable = reinterpret_cast<BarrierFn>(
                Rebase(game::address::function::EnableTrackBarriers));
            enable(status);
            DebugWrite("race barriers restored");
        }
        barriersSuppressed_ = false;
    }

    bool PolicePlayerMode(void** playerVehicleOut, void** playerSimableOut) {
        int gate = 0;
        if (!enabled_) gate = 1;

        void* playerSimable = gate ? nullptr : PlayerSimable();
        if (!gate && !playerSimable) gate = 4;
        void* playerVehicle =
            playerSimable ? VehicleApi::Find(playerSimable) : nullptr;
        if (!gate && !playerVehicle) gate = 5;
        if (!gate && !ContainsCop(VehicleApi::Name(playerVehicle))) gate = 6;

        if (gate != lastModeGate_ && debugLog_) {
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
            lastModeGate_ = gate;
        }
        if (gate) return false;
        if (playerVehicleOut) *playerVehicleOut = playerVehicle;
        if (playerSimableOut) *playerSimableOut = playerSimable;
        return true;
    }

    bool PoliceRaceFeaturesEnabled() {
        return RaceIsActive() &&
            (!requirePursuitRaces_ || reworkPursuitRacesEnabled_);
    }

    bool IsRaceOpponent(
        void* racerSimable, void* playerSimable) {
        if (!racerSimable ||
            racerSimable == playerSimable) {
            return false;
        }
        auto* status = RaceStatus();
        if (!status) return false;
        int count = game::Field<int>(
            status, game::layout::RaceCount);
        if (count < 0) return false;
        if (count > kMaxRaceEntries) {
            count = kMaxRaceEntries;
        }
        for (int index = 0; index < count; ++index) {
            // GRacerInfo::mhSimable is an opaque game handle, not a stable
            // raw Simable pointer. Use the same indexed accessor as the
            // native race code when matching a finish notification.
            if (RacerSimable(index) ==
                racerSimable) {
                return true;
            }
        }
        return false;
    }

    void ClearPoliceRaceFinishLatch() {
        // The event pointer is the publication flag. Clear it first so a
        // reader can never combine a new event with the old opponent list.
        InterlockedExchangePointer(
            &policeRaceFinishedEvent_, nullptr);
        for (int index = 0;
             index < kMaxRaceEntries; ++index) {
            policeRaceFinishedOpponents_[index] =
                nullptr;
        }
        policeRaceFinishedOpponentCount_ = 0;
        policeRaceSearchSuppressionLoggedPursuit_ =
            nullptr;
    }

    bool IsPoliceRaceFinishedOpponent(
        void* racerSimable) {
        if (!racerSimable ||
            InterlockedCompareExchangePointer(
                &policeRaceFinishedEvent_,
                nullptr, nullptr) !=
                RaceParameters()) {
            return false;
        }
        for (int index = 0;
             index <
                 policeRaceFinishedOpponentCount_;
             ++index) {
            if (policeRaceFinishedOpponents_[index] ==
                racerSimable) {
                return true;
            }
        }
        return false;
    }

    bool LatchPoliceRaceFinishedOpponent(
        void* eventIdentity, void* racerSimable) {
        if (!eventIdentity || !racerSimable) {
            return false;
        }
        void* activeEvent =
            InterlockedCompareExchangePointer(
                &policeRaceFinishedEvent_,
                nullptr, nullptr);
        if (activeEvent != eventIdentity) {
            ClearPoliceRaceFinishLatch();
        }
        for (int index = 0;
             index <
                 policeRaceFinishedOpponentCount_;
             ++index) {
            if (policeRaceFinishedOpponents_[index] ==
                racerSimable) {
                return false;
            }
        }
        if (policeRaceFinishedOpponentCount_ >=
            kMaxRaceEntries) {
            return false;
        }

        policeRaceFinishedOpponents_[
            policeRaceFinishedOpponentCount_++] =
                racerSimable;
        // Publish the event only after the payload is complete.
        InterlockedExchangePointer(
            &policeRaceFinishedEvent_,
            eventIdentity);
        return true;
    }

    PoliceRacePursuitState ClassifyPoliceRacePursuit(
        void* pursuit) {
        if (!PursuitApi::IsSupported(pursuit)) {
            return PoliceRacePursuitState::None;
        }
        const auto nativeState =
            PursuitApi::Status(pursuit);
        if (PursuitApi::IsPerpBusted(pursuit) ||
            nativeState == PursuitStatus::Busted) {
            return PoliceRacePursuitState::Busted;
        }
        if (nativeState == PursuitStatus::Evaded) {
            return PoliceRacePursuitState::Evaded;
        }
        if (nativeState == PursuitStatus::Cooldown) {
            return PoliceRacePursuitState::Cooldown;
        }
        return PoliceRacePursuitState::Active;
    }

    PoliceRaceRoster ReadPoliceRaceRoster(
        void* playerSimable) {
        PoliceRaceRoster roster{};
        auto* status = RaceStatus();
        if (!status) return roster;
        int count = game::Field<int>(
            status, game::layout::RaceCount);
        if (count < 0) count = 0;
        if (count > kMaxRaceEntries) {
            count = kMaxRaceEntries;
        }
        for (int index = 0; index < count; ++index) {
            auto* info =
                status + game::layout::RaceInfo +
                index * game::layout::RaceInfoStride;
            if (!IsReadable(
                    info,
                    game::layout::RaceInfoStride)) {
                continue;
            }
            // Match the stock race code: GRacerInfo is indexed by race slot,
            // while the corresponding Simable comes from
            // Game_GetRacerElement(index + 1). mhSimable is a game handle and
            // can legitimately contain zero even for a live participant.
            void* simable = RacerSimable(index);
            if (!simable || simable == playerSimable) {
                continue;
            }
            ++roster.opponents;
            if (info[game::layout::RacerBusted]) {
                ++roster.arrested;
                continue;
            }
            if (info[game::layout::RacerFinished] ||
                IsPoliceRaceFinishedOpponent(
                    simable)) {
                ++roster.escaped;
            } else if (
                info[game::layout::RacerKnockedOut] ||
                info[game::layout::RacerTotalled] ||
                info[game::layout::RacerEngineBlown]) {
                ++roster.disabledWithoutArrest;
            }
        }
        return roster;
    }

    bool RacerInfoAllowsTarget(void* simable) {
        if (IsPoliceRaceFinishedOpponent(simable)) {
            return false;
        }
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
                info[game::layout::RacerKnockedOut] ||
                info[game::layout::RacerTotalled] ||
                info[game::layout::RacerEngineBlown] ||
                info[game::layout::RacerBusted] ||
                info[game::layout::RacerChallengeComplete] ||
                info[game::layout::RacerFinished] ||
                info[game::layout::RacerDidNotFinish];
            return !eliminated;
        }
        return false;
    }

    bool IsUsableRacer(void* wantedSimable) {
        if (!wantedSimable || !RacerInfoAllowsTarget(wantedSimable)) return false;
        void* vehicle = VehicleApi::Find(wantedSimable);
        return vehicle && VehicleApi::IsActive(vehicle) && !VehicleApi::IsDestroyed(vehicle);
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
            detectionRangeMeters_ * detectionRangeMeters_;
        if (target.distanceToPlayerSquared > maximumDistanceSquared) {
            return false;
        }
        if (target.distanceToPlayerSquared <=
            kCloseRangeDetectionMeters * kCloseRangeDetectionMeters) {
            return true;
        }

        const Vector3* playerPosition = VehicleApi::Position(playerVehicle);
        const Vector3* targetPosition = VehicleApi::Position(target.vehicle);
        Vector3 heading{};
        if (!playerPosition || !targetPosition ||
            !VehicleApi::Heading(playerVehicle, &heading)) {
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
        return directionDot >= detectionFovCosine_;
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
        void* manager, void* vehicle, int* rosterCount = nullptr) {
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
            char line[288]{};
            wsprintfA(
                line,
                "SoundAI player unit detach: sound=%p vehicle=%p "
                "activity=%ld voice=%ld roster=%ld->%ld",
                update.previousActivity,
                update.previousVehicle,
                update.detachSucceeded ? 1 : 0,
                update.voiceActorRemoveAttempted
                    ? (update.voiceActorRemoveSucceeded ? 1 : 0)
                    : -1,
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
            char line[320]{};
            wsprintfA(
                line,
                "SoundAI player unit attach: sound=%p vehicle=%p "
                "activity=%ld voice=%ld actors=%ld->%ld "
                "unitId=%lu actor=%p "
                "roster=%ld->%ld",
                update.activity, update.vehicle,
                update.activityAttachSucceeded ? 1 : 0,
                update.voiceActorAddSucceeded ? 1 : 0,
                update.voiceActorsBefore,
                update.voiceActorsAfter,
                update.voiceActorId,
                update.voiceActor,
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
                ? playerSoundAiRegistration_.ResolveActivity(
                      manager)
                : nullptr;
        const bool sameRejectedIdentity =
            shouldRegister &&
            !playerSoundAiRegistration_.IsRegistered() &&
            desiredActivity &&
            desiredActivity == rejectedSoundAiActivity_ &&
            playerVehicle == rejectedSoundAiVehicle_ &&
            playerSimable == rejectedSoundAiSimable_;
        if (sameRejectedIdentity) {
            return;
        }
        if (shouldRegister &&
            !playerSoundAiRegistration_.IsRegistered() &&
            static_cast<LONG>(
                nextSoundAiRegistrationAttemptAt_ - now) > 0) {
            return;
        }

        int rosterBefore = -1;
        ReadCopManagerPoliceRoster(
            manager, nullptr, nullptr, &rosterBefore);
        const auto update =
            playerSoundAiRegistration_.Synchronize(
                manager, playerVehicle, playerSimable,
                shouldRegister);
        int rosterAfter = -1;
        ReadCopManagerPoliceRoster(
            manager, nullptr, nullptr, &rosterAfter);
        LogPlayerSoundAiRegistration(
            update, rosterBefore, rosterAfter);

        if (update.attachSucceeded) {
            nextSoundAiRegistrationAttemptAt_ = 0;
            rejectedSoundAiActivity_ = nullptr;
            rejectedSoundAiVehicle_ = nullptr;
            rejectedSoundAiSimable_ = nullptr;
            soundAiRegistrationFailureLogged_ = false;
            DebugWrite(
                "PlayerCar registered as a native EAXCop radio actor "
                "outside AICopManager AI roster");
            return;
        }
        if (!shouldRegister) {
            nextSoundAiRegistrationAttemptAt_ = 0;
            rejectedSoundAiActivity_ = nullptr;
            rejectedSoundAiVehicle_ = nullptr;
            rejectedSoundAiSimable_ = nullptr;
            soundAiRegistrationFailureLogged_ = false;
            return;
        }
        if (update.activityUnavailable) {
            nextSoundAiRegistrationAttemptAt_ = now + 1000u;
            if (!soundAiRegistrationFailureLogged_) {
                DebugWrite(
                    "SoundAI activity unavailable or vtable mismatch; "
                    "player voice-unit registration will retry");
                soundAiRegistrationFailureLogged_ = true;
            }
        } else if (
            update.attachAttempted &&
            !update.attachSucceeded) {
            nextSoundAiRegistrationAttemptAt_ = 0;
            rejectedSoundAiActivity_ = update.activity;
            rejectedSoundAiVehicle_ = playerVehicle;
            rejectedSoundAiSimable_ = playerSimable;
            if (!soundAiRegistrationFailureLogged_) {
                DebugWrite(
                    update.activityAttachSucceeded
                        ? "SoundAI failed to create PlayerCar EAXCop actor; "
                          "retry suppressed until the activity or PlayerCar "
                          "identity changes"
                        : "SoundAI rejected PlayerCar Attach; retry suppressed "
                    "until the activity or PlayerCar identity changes");
                soundAiRegistrationFailureLogged_ = true;
            }
        }
    }

    void SynchronizePoliceRadioContext() {
        void* pursuit =
            PursuitApi::IsSupported(
                playerRegisteredPursuit_)
                ? playerRegisteredPursuit_
                : nullptr;
        const bool active =
            PlayerPursuitPresentationActive();
        const bool cooldown =
            active && pursuit &&
            PursuitApi::InCooldown(pursuit);
        const bool offenderBusted =
            pursuit &&
            (PursuitApi::IsPerpBusted(pursuit) ||
             PursuitApi::Status(pursuit) ==
                 PursuitStatus::Busted);
        const auto update = policeRadio_.Synchronize(
            playerSoundAiRegistration_.Activity(),
            playerSoundAiRegistration_.VoiceActor(),
            pursuit, active, cooldown,
            offenderBusted,
            GetTickCount());

        if (update.outcomeHoldStarted) {
            char line[176]{};
            wsprintfA(
                line,
                "police radio retaining busted pursuit outcome: "
                "pursuit=%p",
                pursuit);
            DebugWrite(line);
        }
        if (update.bustedOutcome.dispatched) {
            char line[256]{};
            wsprintfA(
                line,
                "native AI-offender busted radio outcome dispatched: "
                "pursuit=%p previousState=%ld previousFocus=%ld "
                "actors=%ld",
                pursuit,
                update.bustedOutcome.previousState,
                update.bustedOutcome.previousFocus,
                update.bustedOutcome.voiceActorCount);
            DebugWrite(line);
        }
        if (update.startContext.prepared) {
            char line[224]{};
            wsprintfA(
                line,
                "native police radio start context prepared: "
                "focus=%ld->%ld flags=%08lX->%08lX",
                update.startContext.previousFocus,
                update.startContext.focus,
                update.startContext.previousFlags,
                update.startContext.flags);
            DebugWrite(line);
        }
        if (update.startReport.dispatched) {
            char line[320]{};
            wsprintfA(
                line,
                "native PlayerCar pursuit-start radio report "
                "dispatched: pursuit=%p actor=%p state=%ld->%ld "
                "pursuitState=%ld focus=%ld actors=%ld leader=%ld "
                "strategy=%p stage=%ld->%ld dispatch=%p",
                pursuit,
                update.startReport.actor,
                update.startReport.actorStateBefore,
                update.startReport.actorStateAfter,
                update.startReport.pursuitState,
                update.startReport.focus,
                update.startReport.voiceActorCount,
                update.startReport.leaderAccepted ? 1 : 0,
                update.startReport.strategyFlow,
                update.startReport.strategyStageBefore,
                update.startReport.strategyStageAfter,
                update.startReport.dispatcher);
            DebugWrite(line);
        } else if (
            update.startReport.actor &&
            update.startReport.leaderAttempted) {
            char line[288]{};
            wsprintfA(
                line,
                "native PlayerCar pursuit-start radio report "
                "rejected: pursuit=%p actor=%p state=%ld->%ld "
                "pursuitState=%ld actors=%ld leader=%ld/%ld "
                "strategy=%p stage=%ld->%ld dispatch=%p/%ld",
                pursuit,
                update.startReport.actor,
                update.startReport.actorStateBefore,
                update.startReport.actorStateAfter,
                update.startReport.pursuitState,
                update.startReport.voiceActorCount,
                update.startReport.leaderAttempted ? 1 : 0,
                update.startReport.leaderAccepted ? 1 : 0,
                update.startReport.strategyFlow,
                update.startReport.strategyStageBefore,
                update.startReport.strategyStageAfter,
                update.startReport.dispatcher,
                update.startReport.dispatcherAvailable ? 1 : 0);
            DebugWrite(line);
        }
        if (update.outcomeHoldFinished) {
            DebugWrite(
                update.outcomeWasDispatched
                    ? "police radio busted outcome playback completed; "
                      "terminal state remains latched"
                    : "police radio busted outcome unavailable; "
                      "no native voice actor accepted the report");
        }
        if (update.outcomeStateReleased) {
            DebugWrite(
                "police radio released busted outcome after SoundAI "
                "detached the completed pursuit");
        }
        if (update.cooldownRecovery.restored) {
            char line[192]{};
            wsprintfA(
                line,
                "police radio target reacquired: "
                "pursuit=%p focus=%ld->%ld",
                pursuit,
                update.cooldownRecovery.previousFocus,
                update.cooldownRecovery.focus);
            DebugWrite(line);
        }

        if (!policeRadio_.IsActive()) {
            radioPromotionLoggedPursuit_ = nullptr;
            radioPromotionFailureLoggedPursuit_ = nullptr;
        }
    }

    void SynchronizePoliceBullhorn(
        void* playerVehicle, DWORD now) {
        void* pursuit =
            PursuitApi::IsSupported(
                policePursuitSession_.activePursuit)
                ? policePursuitSession_.activePursuit
                : nullptr;
        const bool pursuitActive =
            policeBullhornEnabled_ &&
            PlayerPursuitPresentationActive() &&
            pursuit &&
            !PursuitApi::InCooldown(pursuit);

        void* targetVehicle = nullptr;
        float distanceSquared = 0.0f;
        bool commandEligible = false;
        auto* activeTarget = pursuitActive
            ? FindPursuitTarget(
                  policePursuitSession_.activeTarget)
            : nullptr;
        if (activeTarget &&
            IsRacerDetected(
                playerVehicle, *activeTarget)) {
            targetVehicle = activeTarget->vehicle;
            const Vector3* playerPosition =
                VehicleApi::Position(playerVehicle);
            const Vector3* targetPosition =
                VehicleApi::Position(targetVehicle);
            if (targetVehicle &&
                VehicleApi::IsActive(targetVehicle) &&
                !VehicleApi::IsDestroyed(targetVehicle) &&
                playerPosition && targetPosition) {
                distanceSquared = DistanceSquared(
                    *playerPosition, *targetPosition);
                commandEligible =
                    distanceSquared <=
                    bullhornRangeMeters_ *
                        bullhornRangeMeters_;
            }
        }

        const auto update = policeBullhorn_.Synchronize(
            playerSoundAiRegistration_.Activity(),
            playerSoundAiRegistration_.VoiceActor(),
            pursuit, pursuitActive,
            commandEligible, now);
        if (update.pursuitChanged) {
            bullhornFailureLoggedPursuit_ = nullptr;
        }
        if (update.speech.invoked) {
            const int distanceMeters = static_cast<int>(
                std::sqrt(distanceSquared) + 0.5f);
            const int targetSpeedKph = targetVehicle
                ? static_cast<int>(
                      VehicleApi::AbsoluteSpeed(
                          targetVehicle) *
                          kKilometersPerHourPerMeterPerSecond +
                      0.5f)
                : 0;
            char line[256]{};
            wsprintfA(
                line,
                "native PlayerCar bullhorn command requested: "
                "pursuit=%p actor=%p target=%p distance=%ldm "
                "targetSpeed=%ldkph actorState=%ld actors=%ld",
                pursuit,
                update.speech.actor,
                policePursuitSession_.activeTarget,
                distanceMeters,
                targetSpeedKph,
                update.speech.actorState,
                update.speech.voiceActorCount);
            DebugWrite(line);
            bullhornFailureLoggedPursuit_ = nullptr;
        } else if (
            update.retryScheduled &&
            bullhornFailureLoggedPursuit_ != pursuit) {
            char line[224]{};
            wsprintfA(
                line,
                "PlayerCar bullhorn voice unavailable; retry scheduled: "
                "pursuit=%p actor=%p attempted=%ld actors=%ld",
                pursuit,
                update.speech.actor,
                update.speech.attempted ? 1 : 0,
                update.speech.voiceActorCount);
            DebugWrite(line);
            bullhornFailureLoggedPursuit_ = pursuit;
        }
        if (!pursuitActive) {
            bullhornFailureLoggedPursuit_ = nullptr;
        }
    }

    void OnSoundAiSyncPursuit(void* soundAi) {
        if (!originalSoundAiSyncPursuit_) return;
        if (!PoliceRuntimeHooksActive()) {
            // GRaceStatus enters loading before PlayerCar and mPlayMode are
            // replaced. Do not restore the promoted pursuit after native
            // SoundAI has begun detaching the outgoing world.
            policeRadio_.Clear();
            radioPromotionLoggedPursuit_ = nullptr;
            radioPromotionFailureLoggedPursuit_ = nullptr;
            originalSoundAiSyncPursuit_(soundAi);
            return;
        }
        originalSoundAiSyncPursuit_(soundAi);

        const auto promotion =
            policeRadio_.PromoteAfterNativeSync(soundAi);
        if (promotion.promoted) {
            radioPromotionFailureLoggedPursuit_ = nullptr;
            if (radioPromotionLoggedPursuit_ !=
                promotion.selectedPursuit) {
                char line[320]{};
                wsprintfA(
                    line,
                    "native police radio pursuit activated: "
                    "sound=%p pursuit=%p nativeAI=%p previous=%p "
                    "state=%ld focus=%ld actors=%ld attached=%ld",
                    promotion.soundAi,
                    promotion.selectedPursuit,
                    promotion.nativeAiPursuit,
                    promotion.previousPursuit,
                    promotion.previousState,
                    promotion.focus,
                    promotion.voiceActorCount,
                    promotion.attachedSelectedPursuit ? 1 : 0);
                DebugWrite(line);
                radioPromotionLoggedPursuit_ =
                    promotion.selectedPursuit;
            }
            return;
        }

        if (promotion.attempted &&
            radioPromotionFailureLoggedPursuit_ !=
                promotion.selectedPursuit) {
            char line[256]{};
            wsprintfA(
                line,
                "native police radio pursuit activation failed: "
                "sound=%p selected=%p nativeAI=%p state=%ld "
                "actors=%ld",
                promotion.soundAi,
                promotion.selectedPursuit,
                promotion.nativeAiPursuit,
                promotion.previousState,
                promotion.voiceActorCount);
            DebugWrite(line);
            radioPromotionFailureLoggedPursuit_ =
                promotion.selectedPursuit;
        }
    }

    bool ClearPlayerLocalOffenderPursuitLink(
        void* playerVehicle) {
        void* playerAi = VehicleApi::Ai(playerVehicle);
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
        return VehicleApi::AiPursuit(playerAi) == nullptr;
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
            !policePlayerSimable_;
        if (policePlayerSimable_ &&
            (policePlayerSimable_ != playerSimable ||
             policePlayerVehicle_ != playerVehicle)) {
            ReleasePolicePlayerRequestState();
        }

        // Never call AICopManager::OnAttached for PlayerCar. Although that is
        // the native path for AICopCar, it also inserts the local IVehicle into
        // mIVehicleList. The manager then runs AI ownership/activation methods
        // on it during Update, hiding the rendered car and disabling player
        // control. The pursuit-request branch consumes mPursuitRequestVehicle
        // directly and does not require roster membership.
        policePlayerSimable_ = playerSimable;
        policePlayerVehicle_ = playerVehicle;
        if (!policePursuitRequestTarget_.BindOwner(
                playerSimable)) {
            DebugWrite(
                "failed to construct dedicated native police pursuit target");
            policePlayerSimable_ = nullptr;
            policePlayerVehicle_ = nullptr;
            return false;
        }
        playerPursuitTarget_ =
            policePursuitRequestTarget_.Get();
        playerPursuitAi_.pursuitTarget =
            playerPursuitTarget_;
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
        if (playerRegisteredPursuit_ ||
            registeredPlayerVehicle_) {
            DetachPlayerFromPursuit();
        }
        policePlayerSimable_ = nullptr;
        policePlayerVehicle_ = nullptr;
        policePursuitRequestTarget_.Reset();
        playerPursuitTarget_ = nullptr;
        playerPursuitAi_.pursuitTarget = nullptr;
        playerRegisteredPursuit_ = nullptr;
        registeredPlayerVehicle_ = nullptr;
        policePursuitSession_.Reset();
        nativePursuitJoinFailed_ = false;
        pursuitJoinFailureUntil_ = 0;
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
            registeredPlayerVehicle_ == playerVehicle &&
            PursuitApi::IsSupported(playerRegisteredPursuit_)
                ? playerRegisteredPursuit_
                : nullptr;

        if (nativePursuitJoinFailed_ &&
            policePursuitSession_.IsJoining()) {
            if (playerPursuitTarget_) {
                Clear(playerPursuitTarget_);
            }
            playerPursuitAi_.StartPatrol();
            playerRegisteredPursuit_ = nullptr;
            registeredPlayerVehicle_ = nullptr;
            policePursuitSession_.FailJoin();
            pursuitJoinFailureUntil_ =
                now + kPursuitJoinFailureHudMs;
            nativePursuitJoinFailed_ = false;
            DebugWrite(
                "native police-player pursuit join failed");
            return;
        }

        // Joining an existing racer pursuit does not pass through the new-task
        // callsite. Resolve it from the selected offender after the manager's
        // stock update. Store it in the police-player session, never in
        // AIVehicleHuman::mPursuit (that field drives LocalPlayer's busted path).
        if (!PursuitApi::IsSupported(nativePursuit) &&
            policePursuitSession_.IsJoining()) {
            void* targetVehicle = VehicleApi::Find(
                policePursuitSession_.candidateTarget);
            void* targetAi =
                IsReadable(targetVehicle)
                    ? VehicleApi::Ai(targetVehicle)
                    : nullptr;
            void* targetPursuit =
                IsReadable(targetAi)
                    ? VehicleApi::AiPursuit(targetAi)
                    : nullptr;
            if (playerPursuitAi_.inPursuit &&
                PursuitApi::IsSupported(targetPursuit) &&
                PursuitApi::TargetSimable(PursuitApi::Target(targetPursuit)) ==
                    policePursuitSession_.candidateTarget) {
                nativePursuit = targetPursuit;
                playerRegisteredPursuit_ = targetPursuit;
                registeredPlayerVehicle_ = playerVehicle;
                DebugWrite(
                    "PlayerCar registered with existing native racer pursuit "
                    "without LocalPlayer offender link");
            }
        }

        if (!PursuitApi::IsSupported(nativePursuit)) {
            if (policePursuitSession_.IsActive()) {
                policePursuitSession_.Finish();
                playerPursuitAi_.EndPursuit();
                InterlockedCompareExchangePointer(
                    &pendingPursuitPlayerVehicle_,
                    nullptr, playerVehicle);
                if (playerPursuitTarget_) {
                    Clear(playerPursuitTarget_);
                }
                DebugWrite(
                    "native police-player pursuit ended");
            } else if (
                policePursuitSession_.IsJoining() &&
                static_cast<DWORD>(
                    now -
                    policePursuitSession_.joinStartedAt) >
                    4000u) {
                policePursuitSession_.FailJoin();
                playerPursuitAi_.StartPatrol();
                InterlockedCompareExchangePointer(
                    &pendingPursuitPlayerVehicle_,
                    nullptr, playerVehicle);
                if (playerPursuitTarget_) {
                    Clear(playerPursuitTarget_);
                }
                pursuitJoinFailureUntil_ =
                    now + kPursuitJoinFailureHudMs;
                DebugWrite(
                    "native police-player pursuit join timed out");
            }
            playerRegisteredPursuit_ = nullptr;
            registeredPlayerVehicle_ = nullptr;
            return;
        }

        if (!playerPursuitAi_.inPursuit) {
            // EndPursuit is the native participant-side lifetime signal. Do not
            // keep a stale task merely because its memory still has a valid
            // AIPursuit vtable.
            policePursuitSession_.Finish();
            playerRegisteredPursuit_ = nullptr;
            registeredPlayerVehicle_ = nullptr;
            return;
        }

        void* target =
            PursuitApi::TargetSimable(PursuitApi::Target(nativePursuit));
        void* expected =
            policePursuitSession_.IsJoining()
                ? policePursuitSession_.candidateTarget
                : policePursuitSession_.activeTarget;
        if (!target || (expected && target != expected)) {
            const auto status =
                PursuitApi::Status(nativePursuit);
            const bool completed =
                cpa::nfs::IsCompletedPursuit(
                    status,
                    PursuitApi::IsPerpBusted(nativePursuit));

            if (completed &&
                policePursuitSession_.IsActive()) {
                // AIPursuit clears or recycles its target while winding down a
                // completed AI-offender task. This is normal teardown, not an
                // offender mismatch. Remove only the PlayerCar participant and
                // leave the radio controller's terminal reference to expire
                // independently after its final dispatch.
                PursuitApi::RemoveVehicle(
                    nativePursuit, playerVehicle);
                playerPursuitAi_.StartPatrol();
                if (playerPursuitTarget_) {
                    Clear(playerPursuitTarget_);
                }
                playerRegisteredPursuit_ = nullptr;
                registeredPlayerVehicle_ = nullptr;
                policePursuitSession_.Finish();
                pursuitJoinFailureUntil_ = 0;
                DebugWrite(
                    "completed police-player pursuit detached normally");
                return;
            }

            // Fail closed. A malformed request must never turn PlayerCar into
            // the offender or leave it attached to another racer's pursuit.
            PursuitApi::RemoveVehicle(nativePursuit, playerVehicle);
            playerPursuitAi_.StartPatrol();
            if (playerPursuitTarget_) {
                Clear(playerPursuitTarget_);
            }
            playerRegisteredPursuit_ = nullptr;
            registeredPlayerVehicle_ = nullptr;
            policePursuitSession_.FailJoin();
            pursuitJoinFailureUntil_ =
                now + kPursuitJoinFailureHudMs;
            DebugWrite(
                "rejected police-player pursuit with mismatched offender");
            return;
        }

        const bool firstActivation =
            !policePursuitSession_.OwnsPursuit(nativePursuit);
        if (!policePursuitSession_.Activate(
                nativePursuit, target)) {
            return;
        }
        pursuitJoinFailureUntil_ = 0;
        playerRegisteredPursuit_ = nativePursuit;
        registeredPlayerVehicle_ = playerVehicle;
        focusRacer_ = target;
        playerPursuitAi_.pursuitTarget =
            PursuitApi::Target(nativePursuit);
        playerPursuitAi_.targetSimable = target;
        const bool cooldown =
            PursuitApi::InCooldown(nativePursuit);
        policePursuitSession_.SetCooldown(cooldown);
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

        void* playerAi = VehicleApi::Ai(playerVehicle);
        if (!IsReadable(playerAi)) return false;
        if (policePursuitSession_.IsJoining() ||
            policePursuitSession_.IsActive() ||
            PursuitApi::IsSupported(playerRegisteredPursuit_) ||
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
            policePursuitRequestTarget_.Get();
        if (!IsReadable(nativeTarget)) {
            return false;
        }
        playerPursuitAi_.StartPatrol();
        playerPursuitAi_.pursuitTarget = nativeTarget;
        playerPursuitAi_.targetSimable = offender.simable;
        playerPursuitAi_.targetVehicle = offender.vehicle;
        Acquire(nativeTarget, offender.simable);
        if (!PursuitApi::TargetActive(nativeTarget) ||
            PursuitApi::TargetSimable(nativeTarget) != offender.simable) {
            return false;
        }

        // AICopManager's request contract is intentionally two-stage:
        // IPursuitAI::PursuitRequest returns the active personal target only while
        // the unit is still idle. SetAICopPursuitGoal cannot be used here because
        // it sets inPursuit=true before the manager reads the request, causing the
        // manager to consume the slot without creating AIPursuit. Arm the native
        // AITarget and let the stock manager call StartPursuit while adding this
        // request-side PlayerCar police unit to the pursuit.
        playerPursuitTarget_ = nativeTarget;
        policePursuitSession_.BeginJoin(
            playerVehicle, offender.simable,
            GetTickCount());
        nativePursuitJoinFailed_ = false;
        pursuitJoinFailureUntil_ = 0;
        pursuitRequestBrokerRearmedLogged_ = false;
        pursuitRequestBrokerDeferredLogged_ = false;
        InterlockedExchangePointer(
            &pendingPursuitPlayerVehicle_,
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
            enterDown && !enterWasDown_;
        enterWasDown_ = enterDown;

        if (!speedDetectionEnabled_ ||
            IsGameAudioPaused()) {
            speedingCandidate_ = nullptr;
            speedingCandidateSince_ = 0;
            speedingCandidateLastSeenAt_ = 0;
            acceptedSpeedingOffender_ = nullptr;
            policePursuitSession_.SelectCandidate(nullptr);
            return;
        }

        if (policePursuitSession_.HasJoinFailed()) {
            if (static_cast<LONG>(
                    pursuitJoinFailureUntil_ - now) > 0) {
                return;
            }
            policePursuitSession_.Reset();
            pursuitJoinFailureUntil_ = 0;
        }

        if (policePursuitSession_.IsJoining() ||
            policePursuitSession_.IsActive() ||
            PursuitApi::IsSupported(playerRegisteredPursuit_)) {
            speedingCandidate_ = nullptr;
            speedingCandidateSince_ = 0;
            speedingCandidateLastSeenAt_ = 0;
            acceptedSpeedingOffender_ = nullptr;
            return;
        }

        if (acceptedSpeedingOffender_) {
            auto* accepted =
                FindPursuitTarget(acceptedSpeedingOffender_);
            if (!accepted ||
                VehicleApi::AbsoluteSpeed(accepted->vehicle) <
                    speedLimitMetersPerSecond_) {
                DebugWrite(
                    "accepted speeding offender is no longer eligible");
                acceptedSpeedingOffender_ = nullptr;
            } else if (
                static_cast<LONG>(
                    nextPursuitRequestAt_ - now) <= 0 &&
                DispatchNativeCopToSpeedingRacer(
                    playerVehicle, playerSimable, *accepted)) {
                focusRacer_ = accepted->simable;
                playerPursuitAi_.canSeeTarget = true;
                playerPursuitAi_.targetSeenAt = now;
                nextPursuitRequestAt_ =
                    now + pursuitRequestCooldownMs_;
                acceptedSpeedingOffender_ = nullptr;
                speedingCandidate_ = nullptr;
                speedingCandidateSince_ = 0;
                speedingCandidateLastSeenAt_ = 0;

                const int speedKph = static_cast<int>(
                    VehicleApi::AbsoluteSpeed(accepted->vehicle) *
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
        auto* tracked = FindPursuitTarget(speedingCandidate_);
        if (tracked &&
            VehicleApi::AbsoluteSpeed(tracked->vehicle) >=
                speedLimitMetersPerSecond_ &&
            IsRacerDetected(playerVehicle, *tracked)) {
            // Do not switch between two nearby racers every refresh. Once a
            // violation is confirmed, retain that offender while it remains
            // observable; another racer is selected only after this one is lost.
            best = tracked;
            bestIsCurrentlyVisible = true;
        } else {
            float bestDistanceSquared = 3.402823466e+38F;
            for (int i = 0; i < pursuitTargetCount_; ++i) {
                auto& target = pursuitTargets_[i];
                // The player may join an already active native pursuit. Only
                // reject the exact target already owned by this PlayerCar
                // session.
                const bool alreadyRegisteredTarget =
                    PursuitApi::IsSupported(playerRegisteredPursuit_) &&
                    PursuitApi::TargetSimable(
                        PursuitApi::Target(playerRegisteredPursuit_)) ==
                            target.simable;
                if (alreadyRegisteredTarget ||
                    VehicleApi::AbsoluteSpeed(target.vehicle) <
                        speedLimitMetersPerSecond_ ||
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
            if (speedingCandidate_ &&
                static_cast<DWORD>(
                    now - speedingCandidateLastSeenAt_) <
                    kSpeedingTargetLostGraceMs &&
                tracked &&
                VehicleApi::AbsoluteSpeed(tracked->vehicle) >=
                    speedLimitMetersPerSecond_) {
                // A brief FOV/range miss must not make the action prompt and
                // target label alternate. Keep the confirmed offender actionable
                // long enough for a human ENTER press.
                best = tracked;
            } else {
                speedingCandidate_ = nullptr;
                speedingCandidateSince_ = 0;
                speedingCandidateLastSeenAt_ = 0;
                policePursuitSession_.SelectCandidate(nullptr);
                return;
            }
        }
        if (speedingCandidate_ != best->simable) {
            speedingCandidate_ = best->simable;
            speedingCandidateSince_ = now;
            speedingCandidateLastSeenAt_ = now;
            policePursuitSession_.SelectCandidate(best->simable);
            return;
        }
        if (bestIsCurrentlyVisible) {
            speedingCandidateLastSeenAt_ = now;
        }
        if (static_cast<DWORD>(now - speedingCandidateSince_) <
            detectionConfirmationMs_) {
            return;
        }

        // Keep the action target stable while the prompt is visible. This also
        // makes multiple racers deterministic: ENTER always selects the nearest
        // confirmed violation currently in the player's field of view.
        focusRacer_ = best->simable;
        if (enterPressed &&
            static_cast<LONG>(
                nextPursuitRequestAt_ - now) <= 0) {
            acceptedSpeedingOffender_ = best->simable;
            DebugWrite("ENTER pressed for speeding offender");
        }
    }

    PursuitTargetContext* FindPursuitTarget(void* simable) {
        if (!simable) return nullptr;
        for (int i = 0; i < pursuitTargetCount_; ++i) {
            if (pursuitTargets_[i].simable == simable) {
                return &pursuitTargets_[i];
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
            pursuitTargetCount_ = 0;
            focusRacer_ = nullptr;
            return;
        }
        const Vector3* playerPosition = VehicleApi::Position(playerVehicle);
        int count = *reinterpret_cast<int*>(
            status + game::layout::RaceCount);
        if (count < 0) count = 0;
        if (count > kMaxRaceEntries) count = kMaxRaceEntries;
        for (int i = 0; i < count; ++i) {
            void* simable = RacerSimable(i);
            if (!simable || simable == playerSimable) continue;
            void* vehicle = VehicleApi::Find(simable);
            if (!vehicle || !VehicleApi::IsActive(vehicle) || VehicleApi::IsDestroyed(vehicle) ||
                !RacerInfoAllowsTarget(simable)) {
                continue;
            }
            auto& target = refreshed[refreshedCount++];
            target.simable = simable;
            target.vehicle = vehicle;
            target.raceIndex = i;
            void* ai = VehicleApi::Ai(vehicle);
            target.vehicleAi = ai;
            target.pursuit =
                ai ? VehicleApi::AiPursuit(ai) : nullptr;
            const Vector3* position = VehicleApi::Position(vehicle);
            if (playerPosition && position) {
                target.distanceToPlayerSquared =
                    DistanceSquared(*playerPosition, *position);
            }
        }

        for (int i = 0; i < kMaxRaceEntries; ++i) {
            pursuitTargets_[i] =
                i < refreshedCount
                    ? refreshed[i]
                    : PursuitTargetContext{};
        }
        pursuitTargetCount_ = refreshedCount;

        if (!FindPursuitTarget(focusRacer_)) {
            if (focusRacer_) {
                DebugWrite(
                    "focus racer left the pursuit; selecting another");
            }
            focusRacer_ = nullptr;
            float nearest = 3.402823466e+38F;
            for (int i = 0; i < pursuitTargetCount_; ++i) {
                if (pursuitTargets_[i].distanceToPlayerSquared < nearest) {
                    nearest =
                        pursuitTargets_[i].distanceToPlayerSquared;
                    focusRacer_ = pursuitTargets_[i].simable;
                }
            }
            if (focusRacer_) {
                DebugWrite(
                    "selected stable AI racer as HUD pursuit focus");
            }
        }
    }

    void* SelectStableRacer(void* playerVehicle) {
        if (FindPursuitTarget(focusRacer_)) return focusRacer_;
        RefreshPursuitTargets(playerVehicle, PlayerSimable());
        return focusRacer_;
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
        return VehicleApi::FindInterface(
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
            VehicleApi::Position(playerVehicle);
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

            void* vehicle = VehicleApi::Find(simable);
            if (!vehicle || !VehicleApi::IsActive(vehicle) ||
                VehicleApi::IsDestroyed(vehicle) ||
                ContainsCop(VehicleApi::Name(vehicle)) ||
                !VehicleCanBePursued(vehicle)) {
                continue;
            }
            auto& target = refreshed[refreshedCount];
            target.simable = simable;
            target.vehicle = vehicle;
            target.raceIndex = refreshedCount;
            target.vehicleAi = VehicleApi::Ai(vehicle);
            target.pursuit = target.vehicleAi
                ? VehicleApi::AiPursuit(target.vehicleAi)
                : nullptr;
            const Vector3* position = VehicleApi::Position(vehicle);
            if (playerPosition && position) {
                target.distanceToPlayerSquared =
                    DistanceSquared(*playerPosition, *position);
            }
            ++refreshedCount;
        }

        for (int i = 0; i < kMaxRaceEntries; ++i) {
            pursuitTargets_[i] =
                i < refreshedCount
                    ? refreshed[i]
                    : PursuitTargetContext{};
        }
        pursuitTargetCount_ = refreshedCount;
        if (!FindPursuitTarget(focusRacer_)) {
            focusRacer_ = nullptr;
        }
    }

    bool IsPoliceVehicle(void* vehicle, void* ai) {
        return ai &&
            (VehicleApi::IsPoliceAi(ai) || ContainsCop(VehicleApi::Name(vehicle)));
    }


    PursuitTargetContext* SelectBalancedTarget(void* copVehicle) {
        const Vector3* copPosition = VehicleApi::Position(copVehicle);
        PursuitTargetContext* best = nullptr;
        float bestDistance = 3.402823466e+38F;
        for (int i = 0; i < pursuitTargetCount_; ++i) {
            auto& target = pursuitTargets_[i];
            const Vector3* targetPosition = VehicleApi::Position(target.vehicle);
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
        if (!ai || !target || !originalSetCopGoal_) return;
        ++target->assignedCops;
        auto* goal = static_cast<std::uint8_t*>(ai) +
            game::layout::AiCopPursuitInterfaceDelta;
        originalSetCopGoal_(goal, nullptr, target->simable);
    }

    void RefreshNativePursuitState() {
        for (int i = 0; i < pursuitTargetCount_; ++i) {
            auto& target = pursuitTargets_[i];
            if (!target.pursuit) continue;
            const int nativeCopCount =
                PursuitApi::CopCount(target.pursuit);
            target.nativeCopCount =
                nativeCopCount >= 0 &&
                        nativeCopCount <= kMaxActiveVehicleComponents
                    ? nativeCopCount
                    : 0;
            const float cooldownSeconds =
                PursuitApi::CooldownSecondsRemaining(target.pursuit);
            target.cooldownSecondsRemaining =
                std::isfinite(cooldownSeconds) &&
                        cooldownSeconds >= 0.0f
                    ? cooldownSeconds
                    : 0.0f;
            const float arrestProgress =
                PursuitApi::ArrestProgress(target.pursuit);
            target.arrestProgress =
                std::isfinite(arrestProgress) &&
                        arrestProgress >= 0.0f
                    ? arrestProgress
                    : 0.0f;
            target.inSight =
                PursuitApi::PerpInSight(target.pursuit);
            target.canShowBusted =
                PursuitApi::MeterCanShowBusted(target.pursuit);
        }
    }

    void RepairCopTargets(void* playerSimable) {
        for (int i = 0; i < pursuitTargetCount_; ++i) {
            pursuitTargets_[i].assignedCops = 0;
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
            void* vehicle = VehicleApi::Find(simable);
            void* ai = vehicle ? VehicleApi::Ai(vehicle) : nullptr;
            if (!IsPoliceVehicle(vehicle, ai)) continue;
            void* assignedSimable = PursuitApi::TargetSimable(VehicleApi::AiPersonalTarget(ai));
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
            void* vehicle = VehicleApi::Find(simable);
            void* ai = vehicle ? VehicleApi::Ai(vehicle) : nullptr;
            if (!IsPoliceVehicle(vehicle, ai)) continue;
            ++policeCount;

            void* personalTarget = VehicleApi::AiPersonalTarget(ai);
            void* assignedSimable = PursuitApi::TargetSimable(personalTarget);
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

        if (debugLog_ &&
            (policeCount != lastLoggedCopCount_ ||
             pursuitTargetCount_ != lastLoggedTargetCount_)) {
            char line[160]{};
            wsprintfA(
                line,
                "pursuit registry: racers=%ld police=%ld",
                pursuitTargetCount_, policeCount);
            DebugWrite(line);
            lastLoggedCopCount_ = policeCount;
            lastLoggedTargetCount_ = pursuitTargetCount_;
        }
        RefreshNativePursuitState();
    }

    void RetargetAllCops(
        void* playerVehicle, void* playerSimable, void* racer) {
        (void)playerVehicle;
        void* pursuit =
            PursuitApi::IsSupported(playerRegisteredPursuit_)
                ? playerRegisteredPursuit_
                : nullptr;
        void* globalTarget = pursuit ? PursuitApi::Target(pursuit) : nullptr;
        if (racer) {
            Acquire(globalTarget, racer);
        } else if (PursuitApi::TargetSimable(globalTarget) == playerSimable) {
            Clear(globalTarget);
        }
        RepairCopTargets(playerSimable);
    }

    bool IsExecutableProtection(DWORD protection) {
        return cpa::GameMemory::IsExecutableProtection(protection);
    }

    bool IsExternalExecutableHook(const void* address) {
        return cpa::GameMemory::IsExternalExecutableAddress(address);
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
        if (abilityPatchesInstalled_ || abilityPatchAttempts_ >= 10) return;
        const DWORD now = GetTickCount();
        if (static_cast<LONG>(nextAbilityPatchAttemptAt_ - now) > 0) return;
        nextAbilityPatchAttemptAt_ = now + 1000;
        ++abilityPatchAttempts_;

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

        for (auto& binding : abilityKeys_) {
            binding.instruction = FindAbilityKeyInstruction(
                reworkBase, imageSize,
                static_cast<std::uint8_t>(binding.originalKey),
                static_cast<std::uint8_t>(binding.configuredKey));
            if (!binding.instruction) {
                if (!abilityPatchMismatchLogged_) {
                    DebugWrite(
                        "Rework Extras ability keys not unpacked yet; retrying scan");
                    abilityPatchMismatchLogged_ = true;
                }
                return;
            }
        }

        for (const auto& binding : abilityKeys_) {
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
        abilityPatchesInstalled_ = true;
        DebugWrite("Rework Extras police ability keys patched from INI");
    }

    void SetPolicePlayerMinimapClassification(bool enabled) {
        if (enabled == minimapPoliceClassificationEnabled_) return;
        minimapPoliceClassificationEnabled_ = enabled;
        if (!enabled) {
            minimapPlayerMarkerStyleLogged_ = false;
        }
        DebugWrite(
            enabled
                ? "local player minimap marker styled as police"
                : "normal player minimap marker restored");
    }

    void ApplyPolicePlayerMinimapStyle(void* minimap) {
        if (!minimapPoliceClassificationEnabled_ ||
            !IsReadable(
                minimap,
                game::layout::HudMinimapPlayerMarkerOverlay +
                    sizeof(void*))) {
            return;
        }

        std::uint32_t color = 0xFFCCCCCCu;
        if (PlayerPursuitPresentationActive()) {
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
        if (!cpa::GameMemory::IsExecutableAddress(
                reinterpret_cast<void*>(setColor))) {
            return;
        }
        constexpr std::size_t kPlayerMarkerOffsets[] = {
            game::layout::HudMinimapPlayerMarker,
            game::layout::HudMinimapPlayerMarkerOverlay,
        };
        bool styledMarker = false;
        for (const auto offset : kPlayerMarkerOffsets) {
            void* marker = game::Field<void*>(minimap, offset);
            if (IsReadable(marker)) {
                setColor(marker, color);
                styledMarker = true;
            }
        }
        if (styledMarker && !minimapPlayerMarkerStyleLogged_) {
            DebugWrite(
                "dedicated local-player minimap marker recolored as police");
            minimapPlayerMarkerStyleLogged_ = true;
        }
    }

    void ResetBustedAiStopState() {
        bustedAiStopTarget_ = nullptr;
        nextBustedAiStopGoalAt_ = 0;
        bustedAiStopGoalLogged_ = false;
    }

    void UpdateBustedAiRacerControl(DWORD now) {
        void* pursuit =
            policePursuitSession_.activePursuit;
        const bool busted =
            policePursuitSession_.IsActive() &&
            PursuitApi::IsSupported(pursuit) &&
            (PursuitApi::IsPerpBusted(pursuit) ||
             PursuitApi::Status(pursuit) ==
                 PursuitStatus::Busted);
        if (!busted) {
            ResetBustedAiStopState();
            return;
        }

        auto* target = FindPursuitTarget(
            policePursuitSession_.activeTarget);
        if (!target || !IsReadable(target->simable) ||
            !IsReadable(target->vehicle)) {
            return;
        }
        if (bustedAiStopTarget_ != target->simable) {
            ResetBustedAiStopState();
            bustedAiStopTarget_ = target->simable;
        }
        if (static_cast<LONG>(
                nextBustedAiStopGoalAt_ - now) > 0) {
            return;
        }
        if (bustedAiStopGoalLogged_) return;
        nextBustedAiStopGoalAt_ =
            now + kBustedAiStopGoalRefreshMs;

        if (VehicleApi::CommitRacerBust(target->vehicle)) {
            char line[192]{};
            wsprintfA(
                line,
                "native racer arrest committed through "
                "IRacerBustState: target=%p vehicle=%p",
                target->simable, target->vehicle);
            DebugWrite(line);
            bustedAiStopGoalLogged_ = true;
            return;
        }

        // Stock racers may expose IPursuitAI instead of Rework's
        // IRacerBustState controller. Keep the native StopShort goal as a
        // compatibility fallback for those vehicles.
        void* pursuitAi = VehicleApi::FindInterface(
            target->vehicle,
            game::address::function::
                GetPursuitAiInterfaceHandle);
        if (!IsReadable(pursuitAi) ||
            !VehicleApi::SetRacerBustedGoal(
                target->simable, pursuitAi)) {
            return;
        }
        if (!bustedAiStopGoalLogged_) {
            char line[192]{};
            wsprintfA(
                line,
                "native AIGoalStopShort assigned to busted racer: "
                "target=%p pursuitAI=%p",
                target->simable, pursuitAi);
            DebugWrite(line);
            bustedAiStopGoalLogged_ = true;
        }
    }

    void FinalizePoliceRace(
        void* playerSimable, bool victory) {
        playerPursuitAi_.SetRacePursuitLock(false);
        if (!originalNotifyRaceFinished_ ||
            !IsReadable(playerSimable) ||
            policeRaceResolutionInProgress_) {
            return;
        }

        if (policePursuitSession_.IsActive() ||
            policePursuitSession_.IsJoining() ||
            PursuitApi::IsSupported(
                playerRegisteredPursuit_)) {
            DetachPlayerFromPursuit();
        }
        policeRadio_.Clear();
        policeBullhorn_.Clear();
        UpdatePlayerPoliceLights(
            playerPoliceLightsVehicle_, false);

        policeRaceResolutionInProgress_ = true;
        const int result =
            originalNotifyRaceFinished_(playerSimable);
        policeRaceResolutionInProgress_ = false;
        policeRace_.MarkFinalized();
        ClearPoliceRaceFinishLatch();

        char line[192]{};
        wsprintfA(
            line,
            "police %s objective handed to native race finish: "
            "player=%p result=%ld arrested=%ld/%ld",
            victory ? "victory" : "failure",
            playerSimable, result,
            policeRace_.ArrestedCount(),
            policeRace_.OpponentCount());
        DebugWrite(line);
    }

    bool UpdatePoliceRaceObjective(
        void* playerVehicle,
        void* playerSimable,
        DWORD now) {
        const bool raceActive =
            PoliceArrestRaceActive();
        const int raceMode =
            raceActive ? CurrentRaceType() : -1;
        const PoliceRaceRoster roster =
            ReadPoliceRaceRoster(playerSimable);

        void* pursuitTarget =
            policePursuitSession_.activeTarget;
        if (IsPoliceRaceFinishedOpponent(
                pursuitTarget)) {
            // A finish notification is authoritative even when
            // GRacerInfo::mFinishedRacing is published later in the frame.
            // End only this unit's pursuit; the police race remains active
            // and will select another unresolved opponent.
            InterlockedExchangePointer(
                &pendingPursuitPlayerVehicle_, nullptr);
            playerPursuitRequestInFlightVehicle_ =
                nullptr;
            DetachPlayerFromPursuit();
            ResetBustedAiStopState();
            focusRacer_ = nullptr;
            nextRetargetAt_ = 0;
            nextPoliceRacePursuitAt_ =
                now + pursuitRequestCooldownMs_;
            DebugWrite(
                "finished racer detached from police pursuit; "
                "race objective continues");
        }

        void* pursuit =
            policePursuitSession_.activePursuit;
        PoliceRacePursuitState pursuitState =
            PoliceRacePursuitState::None;
        if (policePursuitSession_.IsActive() &&
            PursuitApi::IsSupported(pursuit)) {
            MaintainPoliceRacePursuitChase(
                pursuit);
            pursuitState =
                ClassifyPoliceRacePursuit(pursuit);
        }

        const auto update = policeRace_.Synchronize(
            RaceParameters(), raceMode, raceActive,
            roster, pursuitState, now);
        if (update.started) {
            policeRaceFinishSuppressionLogged_ = false;
            nextPoliceRacePursuitAt_ = now;
            char line[160]{};
            wsprintfA(
                line,
                "police %s objective active: arrest all %ld racers",
                raceMode == 0 ? "Sprint" : "Circuit",
                roster.opponents);
            DebugWrite(line);
        }
        if (update.objectiveChanged) {
            char line[192]{};
            wsprintfA(
                line,
                "police race objective: arrested=%ld/%ld "
                "escaped=%ld disabled=%ld",
                roster.arrested, roster.opponents,
                roster.escaped,
                roster.disabledWithoutArrest);
            DebugWrite(line);
        }
        if (update.detachCompletedPursuit) {
            DetachPlayerFromPursuit();
            ResetBustedAiStopState();
            nextPoliceRacePursuitAt_ =
                now + pursuitRequestCooldownMs_;
        }

        if (update.finalizeVictory ||
            update.finalizeFailure) {
            FinalizePoliceRace(
                playerSimable,
                update.finalizeVictory);
            return true;
        }
        if (!policeRace_.IsRunning() ||
            policePursuitSession_.IsJoining() ||
            policePursuitSession_.IsActive() ||
            PursuitApi::IsSupported(
                playerRegisteredPursuit_) ||
            static_cast<LONG>(
                nextPoliceRacePursuitAt_ - now) > 0) {
            return false;
        }

        PursuitTargetContext* target =
            FindPursuitTarget(focusRacer_);
        if (!target && pursuitTargetCount_ > 0) {
            float nearest =
                3.402823466e+38F;
            for (int index = 0;
                 index < pursuitTargetCount_;
                 ++index) {
                if (pursuitTargets_[index].
                        distanceToPlayerSquared <
                    nearest) {
                    nearest = pursuitTargets_[index].
                        distanceToPlayerSquared;
                    target = &pursuitTargets_[index];
                }
            }
        }
        if (!target) return false;

        focusRacer_ = target->simable;
        if (!DispatchNativeCopToSpeedingRacer(
                playerVehicle, playerSimable,
                *target)) {
            nextPoliceRacePursuitAt_ = now + 250u;
            return false;
        }
        playerPursuitAi_.SetRacePursuitLock(true);
        nextPoliceRacePursuitAt_ =
            now + pursuitRequestCooldownMs_;
        char line[192]{};
        wsprintfA(
            line,
            "police race pursuit dispatched automatically: "
            "target=%p race=%ld unit=%p",
            target->simable, target->raceIndex + 1,
            playerVehicle);
        DebugWrite(line);
        return false;
    }

    void UpdatePlayerPoliceLights(
        void* playerVehicle, bool active) {
        if (playerPoliceLightsVehicle_ != playerVehicle) {
            if (IsReadable(playerPoliceLightsVehicle_)) {
                VehicleApi::SetPoliceLights(
                    playerPoliceLightsVehicle_, false);
            }
            playerPoliceLightsVehicle_ =
                IsReadable(playerVehicle) ? playerVehicle : nullptr;
            playerPoliceLightsActive_ = false;
        }
        if (!playerPoliceLightsVehicle_ ||
            playerPoliceLightsActive_ == active) {
            return;
        }
        VehicleApi::SetPoliceLights(
            playerPoliceLightsVehicle_, active);
        playerPoliceLightsActive_ = active;
        DebugWrite(
            active
                ? "native PlayerCar police-light channels enabled"
                : "native PlayerCar police-light channels disabled");
    }

    bool PlayerPursuitPresentationActive() {
        if (!PoliceRuntimeHooksActive() ||
            !policePursuitSession_.IsActive() ||
            !playerPursuitAi_.inPursuit) {
            return false;
        }

        void* pursuit = policePursuitSession_.activePursuit;
        if (!PursuitApi::IsSupported(pursuit) ||
            PursuitApi::IsPerpBusted(pursuit)) {
            return false;
        }

        return !cpa::nfs::IsTerminalPursuitStatus(
            PursuitApi::Status(pursuit));
    }

    void UpdateController() {
        void* playerVehicle = nullptr;
        void* playerSimable = nullptr;
        const bool policeMode =
            PolicePlayerMode(&playerVehicle, &playerSimable);
        const bool drivingSessionActive =
            policeMode && PolicePlayerDrivingSessionActive();
        if (!drivingSessionActive) {
            // This flag is consumed by AICopManager and SoundAI hooks that can
            // run at other points in the same frame. Drop it before touching
            // native activity state so neither hook can resurrect the outgoing
            // PlayerCar or pursuit while GRaceStatus is changing worlds.
            InterlockedExchange(&policeRuntimeActive_, 0L);
            policeRadio_.Clear();
            policeBullhorn_.Clear();
            policeRace_.Reset();
            nextPoliceRacePursuitAt_ = 0;
            policeRaceResolutionInProgress_ = false;
            policeRaceFinishSuppressionLogged_ = false;
            ClearPoliceRaceFinishLatch();
            bullhornFailureLoggedPursuit_ = nullptr;
            radioPromotionLoggedPursuit_ = nullptr;
            radioPromotionFailureLoggedPursuit_ = nullptr;
            SynchronizePlayerSoundAiRegistration(
                nullptr, nullptr, false);
            if (wasPoliceMode_) {
                UpdatePlayerPoliceLights(
                    playerPoliceLightsVehicle_, false);
                SetPolicePlayerMinimapClassification(false);
                DetachPlayerFromPursuit();
                ReleasePolicePlayerRequestState();
                RestoreTrackBarriers();
                focusRacer_ = nullptr;
                speedingCandidate_ = nullptr;
                speedingCandidateSince_ = 0;
                speedingCandidateLastSeenAt_ = 0;
                acceptedSpeedingOffender_ = nullptr;
                enterWasDown_ = false;
                nextPursuitRequestAt_ = 0;
                nextPoliceHudPanelRefreshAt_ = 0;
                lastPoliceHudPanelText_[0] = '\0';
                ResetBustedAiStopState();
                InterlockedExchangePointer(
                    &pendingPursuitPlayerVehicle_, nullptr);
                playerPursuitAi_.StartPatrol();
                if (playerPursuitTarget_) {
                    Clear(playerPursuitTarget_);
                }
                playerPursuitAi_.pursuitTarget =
                    playerPursuitTarget_;
                playerAiComObject_ = nullptr;
                playerPursuitAi_.comObject = nullptr;
                playerAttachable_.Reset();
                sirenControllerStateDumped_ = false;
                DebugWrite(
                    policeMode
                        ? "police-player runtime detached for world transition"
                        : "police-player mode ended");
            }
            wasPoliceMode_ = false;
            return;
        }
        if (policePlayerSimable_ &&
            (policePlayerSimable_ != playerSimable ||
             policePlayerVehicle_ != playerVehicle)) {
            InterlockedExchange(&policeRuntimeActive_, 0L);
            // Keep the old COM identity exposed until both native activities have
            // detached from the outgoing PlayerCar.
            SynchronizePlayerSoundAiRegistration(
                nullptr, nullptr, false);
            policeRadio_.Clear();
            policeBullhorn_.Clear();
            bullhornFailureLoggedPursuit_ = nullptr;
            ReleasePolicePlayerRequestState();
            playerAttachable_.Reset();
            playerPursuitAi_.comObject = nullptr;
            playerAiComObject_ = nullptr;
        }
        void* playerAiComObject =
            IsReadable(playerVehicle, sizeof(void*) * 2)
                ? *reinterpret_cast<void**>(
                      static_cast<std::uint8_t*>(playerVehicle) +
                      sizeof(void*))
                : nullptr;
        playerAiComObject_ =
            IsReadable(playerAiComObject)
                ? playerAiComObject
                : nullptr;
        playerPursuitAi_.comObject =
            playerAiComObject_;
        playerAttachable_.SetComObject(
            playerAiComObject_);
        const bool policeArrestRace =
            PoliceArrestRaceActive();
        const bool raceFeatures =
            PoliceRaceFeaturesEnabled() ||
            policeArrestRace;
        if (!wasPoliceMode_) {
            nextRetargetAt_ = 0;
            nextPoliceHudPanelRefreshAt_ = 0;
            lastPoliceHudPanelText_[0] = '\0';
            nextPursuitTelemetryAt_ = 0;
            lastDebugTarget_ = nullptr;
            speedingCandidate_ = nullptr;
            speedingCandidateSince_ = 0;
            speedingCandidateLastSeenAt_ = 0;
            acceptedSpeedingOffender_ = nullptr;
            enterWasDown_ = false;
            nextPursuitRequestAt_ = 0;
            InterlockedExchangePointer(
                &pendingPursuitPlayerVehicle_, nullptr);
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
        wasPoliceMode_ = true;
        InterlockedExchange(
            &worldTransitionCleanupComplete_, 0L);
        InterlockedExchange(&policeRuntimeActive_, 1L);

        const DWORD now = GetTickCount();
        if (!policeArrestRace) {
            playerPursuitAi_.SetRacePursuitLock(
                false);
        } else {
            void* raceTarget =
                policePursuitSession_.IsJoining()
                    ? policePursuitSession_.candidateTarget
                    : policePursuitSession_.activeTarget;
            if ((policePursuitSession_.IsJoining() ||
                 policePursuitSession_.IsActive()) &&
                raceTarget &&
                !IsPoliceRaceFinishedOpponent(
                    raceTarget)) {
                playerPursuitAi_.SetRacePursuitLock(
                    true);
            }
        }
        const bool playerPrepared =
            PreparePolicePlayerRequest(
                playerVehicle, playerSimable);
        SynchronizePlayerSoundAiRegistration(
            playerVehicle, playerSimable,
            playerPrepared);
        SynchronizePolicePlayerPursuit(
            playerVehicle, now);
        SynchronizePoliceRadioContext();
        const bool refreshDue =
            static_cast<LONG>(
                nextRetargetAt_ - now) <= 0;
        if (refreshDue) {
            nextRetargetAt_ =
                now + retargetIntervalMs_;
            if (raceFeatures) {
                RefreshPursuitTargets(
                    playerVehicle, playerSimable);
            } else {
                RefreshFreeRoamTargets(
                    playerVehicle, playerSimable);
            }
        }

        UpdateBustedAiRacerControl(now);
        if (policeArrestRace) {
            const bool raceFinalized =
                UpdatePoliceRaceObjective(
                    playerVehicle, playerSimable, now);
            speedingCandidate_ = nullptr;
            speedingCandidateSince_ = 0;
            speedingCandidateLastSeenAt_ = 0;
            acceptedSpeedingOffender_ = nullptr;
            if (raceFinalized) {
                InterlockedExchange(
                    &policeRuntimeActive_, 0L);
                return;
            }
        } else {
            if (policeRace_.IsActive()) {
                policeRace_.Reset();
                ClearPoliceRaceFinishLatch();
            }
            UpdateSpeedingRacerDetection(
                playerVehicle, playerSimable, now);
        }
        UpdatePlayerPoliceLights(
            playerVehicle,
            PlayerPursuitPresentationActive());
        if (refreshDue) {
            if (auto* focused = FindPursuitTarget(focusRacer_)) {
                playerPursuitAi_.canSeeTarget =
                    policeArrestRace ||
                    IsRacerDetected(
                        playerVehicle, *focused);
                if (playerPursuitAi_.canSeeTarget) {
                    playerPursuitAi_.targetSeenAt = now;
                }
            } else {
                playerPursuitAi_.canSeeTarget = false;
            }
            void* racer = raceFeatures
                ? SelectStableRacer(playerVehicle)
                : focusRacer_;
            RetargetAllCops(playerVehicle, playerSimable, racer);
            SynchronizePolicePlayerPursuit(
                playerVehicle, now);
            SynchronizePlayerPursuitSight();
            LogPlayerPursuitTelemetry(now);
            // AddVehicle changes the target's native contingent immediately.
            RefreshNativePursuitState();
        }
        SynchronizePoliceBullhorn(
            playerVehicle, now);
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
            lastDebugTarget_ = nullptr;
            return;
        }
        const char* vehicleName = VehicleApi::Name(target->vehicle);
        if (!vehicleName || !*vehicleName) vehicleName = "RACER";

        if (target->simable != lastDebugTarget_) {
            char line[224]{};
            wsprintfA(
                line,
                "target: raceIndex=%ld car=%.32s simable=%p ai=%p "
                "pursuit=%p vtable=%p nativeTarget=%p "
                "assignedCops=%ld nativeCops=%ld cooldownSeconds=%ld "
                "sight=%ld",
                target->raceIndex + 1, vehicleName,
                target->simable, target->vehicleAi,
                target->pursuit,
                IsReadable(target->pursuit)
                    ? *reinterpret_cast<void**>(target->pursuit)
                    : nullptr,
                PursuitApi::TargetSimable(PursuitApi::Target(target->pursuit)),
                target->assignedCops, target->nativeCopCount,
                static_cast<int>(
                    target->cooldownSecondsRemaining + 0.5f),
                target->inSight ? 1 : 0);
            DebugWrite(line);
            lastDebugTarget_ = target->simable;
        }
    }

    bool BuildPoliceHudPanelText(
        char* text, int textCapacity,
        PursuitTargetContext** displayedTarget) {
        if (!text || textCapacity <= 0) return false;
        text[0] = '\0';
        const bool policeRaceActive =
            policeRace_.IsActive();
        if (policePursuitSession_.IsActive() &&
            !PlayerPursuitPresentationActive() &&
            !policeRaceActive) {
            if (displayedTarget) *displayedTarget = nullptr;
            return false;
        }

        void* targetSimable = nullptr;
        if (policePursuitSession_.IsActive()) {
            targetSimable =
                policePursuitSession_.activeTarget;
        } else if (policePursuitSession_.IsJoining()) {
            targetSimable =
                policePursuitSession_.candidateTarget;
        } else if (
            policePursuitSession_.HasJoinFailed()) {
            targetSimable =
                policePursuitSession_.candidateTarget;
        } else if (acceptedSpeedingOffender_) {
            targetSimable = acceptedSpeedingOffender_;
        } else if (speedingCandidate_) {
            targetSimable = speedingCandidate_;
        } else {
            targetSimable = focusRacer_;
        }

        auto* target = FindPursuitTarget(targetSimable);
        if (displayedTarget) *displayedTarget = target;
        if (!target) {
            if (!policeRaceActive) return false;
            const char* state =
                policeRace_.Outcome() ==
                        PoliceRaceOutcome::VictoryPending
                    ? "ALL TARGETS BUSTED"
                    : policeRace_.Outcome() ==
                              PoliceRaceOutcome::FailurePending
                        ? "TARGET ESCAPED"
                        : "ACQUIRING TARGET";
            wsprintfA(
                text,
                "POLICE RACE %ld/%ld - %s",
                policeRace_.ArrestedCount(),
                policeRace_.OpponentCount(),
                state);
            return true;
        }

        const char* vehicleName = VehicleApi::Name(target->vehicle);
        if (!vehicleName || !*vehicleName) vehicleName = "RACER";

        if (policePursuitSession_.IsJoining()) {
            if (policeRaceActive) {
                wsprintfA(
                    text,
                    "POLICE %ld/%ld - DISPATCH %.18s",
                    policeRace_.ArrestedCount(),
                    policeRace_.OpponentCount(),
                    vehicleName);
            } else {
                wsprintfA(
                    text, "DISPATCHING TARGET %.24s",
                    vehicleName);
            }
            return true;
        }

        if (policePursuitSession_.HasJoinFailed()) {
            lstrcpynA(
                text, "PURSUIT UNAVAILABLE",
                textCapacity);
            return true;
        }

        if (policePursuitSession_.IsActive()) {
            void* pursuit =
                policePursuitSession_.activePursuit;
            const int unitCount =
                PursuitApi::IsSupported(pursuit)
                    ? PursuitApi::CopCount(pursuit)
                    : target->nativeCopCount;
            const bool cooldown =
                PursuitApi::IsSupported(pursuit) &&
                PursuitApi::InCooldown(pursuit);
            const bool inSight =
                PursuitApi::IsSupported(pursuit)
                    ? PursuitApi::PerpInSight(pursuit)
                    : target->inSight;
            const bool canBust =
                PursuitApi::IsSupported(pursuit) &&
                PursuitApi::MeterCanShowBusted(pursuit);
            const bool busted =
                PursuitApi::IsSupported(pursuit) &&
                (PursuitApi::IsPerpBusted(pursuit) ||
                 PursuitApi::Status(pursuit) ==
                     PursuitStatus::Busted);
            float arrestProgress =
                PursuitApi::IsSupported(pursuit)
                    ? PursuitApi::ArrestProgress(pursuit)
                    : target->arrestProgress;
            if (!std::isfinite(arrestProgress) ||
                arrestProgress < 0.0f) {
                arrestProgress = 0.0f;
            } else if (arrestProgress > 1.0f) {
                arrestProgress = 1.0f;
            }
            const int arrestPercent = static_cast<int>(
                arrestProgress * 100.0f + 0.5f);
            if (policeRaceActive) {
                if (busted) {
                    wsprintfA(
                        text,
                        "POLICE %ld/%ld - %.14s BUSTED",
                        policeRace_.ArrestedCount(),
                        policeRace_.OpponentCount(),
                        vehicleName);
                } else if (cooldown) {
                    wsprintfA(
                        text,
                        "POLICE %ld/%ld - SEARCH %.15s",
                        policeRace_.ArrestedCount(),
                        policeRace_.OpponentCount(),
                        vehicleName);
                } else if (canBust) {
                    wsprintfA(
                        text,
                        "POLICE %ld/%ld - ARREST %ld%% %.10s",
                        policeRace_.ArrestedCount(),
                        policeRace_.OpponentCount(),
                        arrestPercent, vehicleName);
                } else {
                    wsprintfA(
                        text,
                        "POLICE %ld/%ld - PURSUE %.16s",
                        policeRace_.ArrestedCount(),
                        policeRace_.OpponentCount(),
                        vehicleName);
                }
                return true;
            }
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
            acceptedSpeedingOffender_ ||
            (speedingCandidate_ == target->simable &&
             static_cast<DWORD>(
                 now - speedingCandidateSince_) >=
                 detectionConfirmationMs_);
        if (promptConfirmed) {
            if (acceptedSpeedingOffender_) {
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

        if (showTargetInfo_ || debugTargetOverlay_) {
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
            lastPoliceHudPanelText_[0] = '\0';
            nextPoliceHudPanelRefreshAt_ = 0;
            return;
        }

        const DWORD now = GetTickCount();
        const bool changed =
            lstrcmpA(text, lastPoliceHudPanelText_) != 0;
        if (!changed &&
            static_cast<LONG>(
                nextPoliceHudPanelRefreshAt_ - now) > 0) {
            return;
        }
        if (RequestGenericHudMessage(hud, text)) {
            lstrcpynA(
                lastPoliceHudPanelText_, text,
                static_cast<int>(
                    sizeof(lastPoliceHudPanelText_)));
            nextPoliceHudPanelRefreshAt_ =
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
            policePursuitSession_.activePursuit;
        const bool active =
            PolicePlayerMode(nullptr, nullptr) &&
            PlayerPursuitPresentationActive();
        int unitCount =
            active ? PursuitApi::HudUnitCount(pursuit) : 0;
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
            active ? PursuitApi::ArrestProgress(pursuit) : 0.0f;
        if (!std::isfinite(arrestProgress) ||
            arrestProgress < 0.0f) {
            arrestProgress = 0.0f;
        } else if (arrestProgress > 1.0f) {
            arrestProgress = 1.0f;
        }
        const bool busted =
            active &&
            (PursuitApi::IsPerpBusted(pursuit) ||
             PursuitApi::Status(pursuit) ==
                 PursuitStatus::Busted);

        // This is the exact model route used by speed.exe:0x6F1946..0x6F195D.
        // In particular, the normalized arrest meter belongs to board +0x40,
        // while the UNITS integer belongs to board +0x58.
        setVisible(boardInterface, active);
        setArrestProgress(
            boardInterface, arrestProgress, busted);
        setUnitCount(boardInterface, unitCount);

        if (active && !nativePursuitBoardActiveLogged_) {
            DebugWrite(
                "native pursuit board bound to focused AI-racer pursuit");
            nativePursuitBoardActiveLogged_ = true;
        } else if (!active) {
            nativePursuitBoardActiveLogged_ = false;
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
        for (void* candidate : recentCarSfxContainers_) {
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
        if (IsCarSfxSiren(lastPlayerSirenController_) &&
            IsReadable(
                lastPlayerSirenOwner_,
                game::CarSfxContainer::MinimumReadableSize) &&
            lastPlayerSirenOwner_->State() == audioState) {
            return true;
        }

        auto* cursor = owner->ActiveComponents();
        game::CarSfxComponent* tail = nullptr;
        for (int i = 0; cursor && i < 64; ++i) {
            if (!IsReadable(cursor, sizeof(void*) * 2)) return false;
            if (IsCarSfxSiren(cursor)) {
                lastPlayerSirenController_ =
                    static_cast<game::CarSfxSiren*>(cursor);
                lastPlayerSirenOwner_ = owner;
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
                sizeof(playerSirenPrimaryMixer_)) ||
            !IsReadable(
                siren->ActiveMixer(),
                sizeof(playerSirenActiveMixer_))) {
            return false;
        }
        std::memcpy(
            &playerSirenPrimaryMixer_, siren->PrimaryMixer(),
            sizeof(playerSirenPrimaryMixer_));
        std::memcpy(
            &playerSirenActiveMixer_, siren->ActiveMixer(),
            sizeof(playerSirenActiveMixer_));
        playerSirenBasePitchCents_ =
            playerSirenActiveMixer_.PitchCents();
        playerSirenPitchCents_ =
            playerSirenBasePitchCents_;
        playerSirenActiveMixer_.SetSirenVolumePercent(
            sirenVolumePercent_);
        playerSirenMixerMuted_ =
            liveSirenState_ == kNativeSirenOff ||
            !PolicePlayerMode(nullptr, nullptr);
        if (playerSirenMixerMuted_) {
            playerSirenActiveMixer_.SetMuted();
        }
        siren->PrimaryMixer() = &playerSirenPrimaryMixer_;
        siren->ActiveMixer() = &playerSirenActiveMixer_;
        initialize(siren);

        lastPlayerSirenController_ = siren;
        lastPlayerSirenOwner_ = owner;
        if (!deferredSirenCreatedLogged_) {
            DebugWrite(
                "player CARSFX_Siren created with native fallback mixers");
            deferredSirenCreatedLogged_ = true;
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
        auto* siren = lastPlayerSirenController_;
        if (!IsReadable(siren, game::CarSfxSiren::Size) ||
            !IsCarSfxSiren(siren) ||
            siren->ActiveMixer() != &playerSirenActiveMixer_) {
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
        if (shouldMute == playerSirenMixerMuted_) return;

        if (shouldMute) {
            playerSirenActiveMixer_.SetMuted();
        } else {
            playerSirenActiveMixer_.SetSirenVolumePercent(
                sirenVolumePercent_);
        }
        playerSirenMixerMuted_ = shouldMute;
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

        return cpa::SirenMath::ClampTimeScale((*clockSlot)->TimeScale());
    }

    bool UpdatePlayerSirenPitch() {
        const float timeScale = PlayerSirenTimeScale();
        const int pitchCents = cpa::SirenMath::CalculatePitchCents(
            playerSirenBasePitchCents_, timeScale);
        if (pitchCents == playerSirenPitchCents_) {
            return false;
        }

        playerSirenActiveMixer_.SetPitchCents(pitchCents);
        playerSirenPitchCents_ =
            playerSirenActiveMixer_.PitchCents();
        return true;
    }

    void UpdatePlayerSirenMixer() {
        const bool pitchChanged = UpdatePlayerSirenPitch();
        const bool shouldMute =
            IsGameAudioPaused() ||
            !PolicePlayerMode(nullptr, nullptr) ||
            liveSirenState_ == kNativeSirenOff;
        const bool muteChanged =
            shouldMute != playerSirenMixerMuted_;
        if (muteChanged) {
            SetPlayerSirenMixerMuted(shouldMute);
        } else if (pitchChanged) {
            SubmitPlayerSirenMixer();
        }
    }

    void OnSetSoundControlFlag(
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

        originalSetSoundControlFlag_(enabled, flagIndex, source);

        // Restore only after the game has cleared its native pause state. The
        // regular detector remains authoritative if the clear was rejected.
        if (pauseTransition && enabled == 0) {
            UpdatePlayerSirenMixer();
        }
    }

    void UpdatePoliceSirenBackingState() {
        if (!policeSirenEnabled_) {
            liveSirenState_ = kNativeSirenOff;
            return;
        }
        void* playerSimable = nullptr;
        if (!PolicePlayerMode(nullptr, &playerSimable)) {
            liveSirenState_ = kNativeSirenOff;
            return;
        }
        // Retain the exact owner after the race ends. The results screen stops
        // regular HUD updates, but the final audio snapshot can still use this
        // identity to commit the native off sentinel instead of leaving the last
        // gameplay state latched.
        playerSirenSimable_ = playerSimable;

        // The player's siren must follow its police role, not merely the COP*
        // vehicle name. Patrol keeps the voice stopped; native AIPursuit methods
        // switch the adapter state on when the player actually joins a chase.
        // A busted pursuit remains allocated for its post-arrest sequence, so
        // its terminal state must override the still-live participant adapter.
        liveSirenState_ =
            PlayerPursuitPresentationActive()
                ? sirenOnState_
                : kNativeSirenOff;
        if (!sirenConfiguredStateLogged_) {
            DebugWrite(
                "player siren follows native IPursuitAI pursuit state");
            sirenConfiguredStateLogged_ = true;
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
            if (!copAudioStateDumped_ && IsReadable(body) &&
                *reinterpret_cast<void**>(body) ==
                    reinterpret_cast<void*>(
                        Rebase(game::address::vtable::CopVehicle))) {
                DebugAudioState("AI CopCar", audioState);
                copAudioStateDumped_ = true;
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
            if (!sirenAudioComponentLogged_) {
                DebugWrite("player vehicle audio state found");
                sirenAudioComponentLogged_ = true;
            }
            if (!playerAudioStateDumped_) {
                DebugAudioState("police player", audioState);
                playerAudioStateDumped_ = true;
            }
            if (!sirenControllerStateDumped_) {
                char line[160]{};
                wsprintfA(
                    line,
                    "CARSFX_Siren bind calls observed: %ld",
                    carSfxSirenBindCount_);
                DebugWrite(line);

                const bool hasPlayerController =
                    IsReadable(
                        lastPlayerSirenController_,
                        game::CarSfxSiren::Size) &&
                    IsReadable(
                        lastPlayerSirenOwner_,
                        game::CarSfxContainer::MinimumReadableSize) &&
                    IsCarSfxSiren(lastPlayerSirenController_) &&
                    lastPlayerSirenOwner_->State() == audioState;
                if (hasPlayerController) {
                    DebugSirenController(
                        "police player", lastPlayerSirenController_,
                        lastPlayerSirenOwner_);
                    DebugSirenMixer(
                        lastPlayerSirenController_->ActiveMixer(),
                        lastPlayerSirenController_->Voice());
                    DebugWrite(
                        "player CARSFX_Siren is bound to the active audio state");
                } else {
                    DebugWrite(
                        "no current native CARSFX_Siren controller for the player");
                }
                sirenControllerStateDumped_ = true;
            }
            void* vtable = *reinterpret_cast<void**>(body);
            if (vtable == reinterpret_cast<void*>(
                              Rebase(game::address::vtable::CopVehicle)) &&
                !sirenCopBodyLogged_) {
                DebugWrite("player uses the native CopCar physics body");
                sirenCopBodyLogged_ = true;
            } else if (
                vtable ==
                    reinterpret_cast<void*>(
                        Rebase(game::address::vtable::PlayerVehicle)) &&
                !sirenPlayerBodyLogged_) {
                DebugWrite("player uses the native PlayerCar physics body");
                sirenPlayerBodyLogged_ = true;
            } else if (
                vtable ==
                    reinterpret_cast<void*>(
                        Rebase(game::address::vtable::AiVehicle)) &&
                !sirenAIBodyLogged_) {
                DebugWrite("player uses the native AICar physics body");
                sirenAIBodyLogged_ = true;
            }
            return;
        }
    }

    void OnHudTick(
        void* self, std::uint32_t argument1, std::uint32_t argument2) {
        InstallAbilityKeyPatches();
        UpdateController();
        UpdatePoliceSirenBackingState();
        UpdatePlayerSirenMixer();
        UpdateNativePolicePursuitBoardModel(self);
        originalHudTick_(self, argument1, argument2);
        // The stock HUD dispatcher looks up the local player's pursuit. Bind
        // the board back to the focused AI racer's pursuit after that pass too;
        // the corrected model is then consumed at the start of the next frame.
        UpdateNativePolicePursuitBoardModel(self);
        // The stock tick may begin a world transition (or switch an active race
        // to STANDINGS) and then stop ticking this widget. Perform the complete
        // inactive transition now; waiting for a next frame can leave the old
        // AIPursuit referenced by PlayerCar and SoundAI indefinitely.
        if (!PolicePlayerMode(nullptr, nullptr) ||
            !PolicePlayerDrivingSessionActive()) {
            InterlockedExchange(&policeRuntimeActive_, 0L);
            UpdateController();
        }
        // A completed race can switch to STANDINGS inside the stock tick. There
        // may be no next HUD tick, so apply the new inactive state immediately.
        UpdatePlayerSirenMixer();
        // Apply after the stock tick so a local-player pursuit writer cannot
        // restore BUSTED/EVADE values during this HUD pass.
        ApplyPursuitHud(self);
    }

    void* OnFindInterface(
        void* interfaceList, void* handle) {
        if (interfaceList &&
            interfaceList == playerAiComObject_ &&
            playerPursuitAi_.comObject ==
                interfaceList) {
            if (handle == attachableInterfaceHandle_ &&
                playerAttachable_.comObject ==
                    interfaceList) {
                if (!playerAttachableExposedLogged_) {
                    DebugWrite(
                        "native game requested player IAttachable; "
                        "adapter exposed");
                    playerAttachableExposedLogged_ = true;
                }
                return &playerAttachable_;
            }
            if (handle == pursuitAiInterfaceHandle_) {
                if (!playerPursuitAiExposedLogged_) {
                    DebugWrite(
                        "native game requested player IPursuitAI; "
                        "adapter exposed");
                    playerPursuitAiExposedLogged_ = true;
                }
                return &playerPursuitAi_;
            }
            if (handle == perpetratorInterfaceHandle_ &&
                wasPoliceMode_) {
                if (!playerPerpetratorSuppressedLogged_) {
                    DebugWrite(
                        "player IPerpetrator suppressed in police mode");
                    playerPerpetratorSuppressedLogged_ = true;
                }
                return nullptr;
            }
        }
        return originalFindInterface_
            ? originalFindInterface_(interfaceList, handle)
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
            PursuitApi::TargetSimable(PursuitApi::Target(pursuitTask));
        void* expectedTarget =
            policePursuitSession_.IsJoining()
                ? policePursuitSession_.candidateTarget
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
            PursuitApi::TargetSimable(playerPursuitTarget_),
            playerPursuitAi_.inPursuit ? 1 : 0);
        DebugWrite(resultLine);

        const bool targetMatches =
            expectedTarget &&
            taskTarget == expectedTarget;
        const bool nativeCallbackCompleted =
            playerPursuitAi_.inPursuit;
        if (!nativeAddSucceeded ||
            !targetMatches ||
            !nativeCallbackCompleted) {
            if (nativeAddSucceeded) {
                PursuitApi::RemoveVehicle(
                    pursuitTask, playerVehicle);
            }
            ClearPlayerLocalOffenderPursuitLink(playerVehicle);
            playerRegisteredPursuit_ = nullptr;
            registeredPlayerVehicle_ = nullptr;
            playerPursuitAi_.StartPatrol();
            nativePursuitJoinFailed_ = true;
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
            PursuitApi::RemoveVehicle(
                pursuitTask, playerVehicle);
            playerPursuitAi_.StartPatrol();
            nativePursuitJoinFailed_ = true;
            return;
        }
        playerRegisteredPursuit_ = pursuitTask;
        registeredPlayerVehicle_ = playerVehicle;
        nativePursuitJoinFailed_ = false;
        if (lastRegisteredPursuitTask_ != pursuitTask) {
            lastRegisteredPursuitTask_ = pursuitTask;
            char line[224]{};
            wsprintfA(
                line,
                "police player accepted through native pursuit add path: "
                "task=%p vehicle=%p target=%p",
                pursuitTask, playerVehicle,
                PursuitApi::TargetSimable(PursuitApi::Target(pursuitTask)));
            DebugWrite(line);
        }
    }

    void OnRegisterPolicePlayerWithNewPursuitTask(
        void* pursuitTask, std::uint32_t nativeAddResult) {
        // This callback runs immediately after the original task+0x78 call in the
        // new-pursuit branch at 0x43EE8F. The native call is the registration;
        // this helper only synchronizes the player-side pursuit adapter.
        void* playerVehicle =
            playerPursuitRequestInFlightVehicle_;
        if (!IsReadable(playerVehicle, sizeof(void*) * 2)) {
            return;
        }
        AcceptNativePolicePlayerRegistration(
            pursuitTask, playerVehicle,
            nativeAddResult != 0u);
    }

    void OnCopManagerUpdate(void* manager) {
        if (!PoliceRuntimeHooksActive()) {
            // Cancel the transient broker before the stock manager sees it.
            // Re-presenting an outgoing PlayerCar while GRaceStatus is loading
            // keeps the old AIPursuit activity alive and blocks world teardown.
            CancelOutgoingPolicePlayerPursuitRequest(
                manager);
            policeRadio_.Clear();
            policeBullhorn_.Clear();
            originalCopManagerUpdate_(manager);
            // HUD::Update stops before the pre-race world boundary is fully
            // observable. AICopManager still completes this update, making
            // this the last safe point at which to detach the outgoing
            // PlayerCar from SoundAI and its pursuit.
            CompletePoliceWorldTransitionCleanup();
            return;
        }
        InterlockedExchange(
            &worldTransitionCleanupComplete_, 0L);
        MaintainPoliceRacePursuitChase(
            playerRegisteredPursuit_);
        void* pending = InterlockedCompareExchangePointer(
            &pendingPursuitPlayerVehicle_,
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
                if (!pursuitRequestBrokerRearmedLogged_) {
                    DebugWrite(
                        "late pursuit broker rearmed PlayerCar request "
                        "for native AICopManager update");
                    pursuitRequestBrokerRearmedLogged_ = true;
                }
            } else if (
                request != pending &&
                !pursuitRequestBrokerDeferredLogged_) {
                DebugWrite(
                    "late pursuit broker deferred PlayerCar request; "
                    "native police unit owns request slot");
                pursuitRequestBrokerDeferredLogged_ = true;
            }
        }
        playerPursuitRequestInFlightVehicle_ =
            request && request == pending
                ? request
                : nullptr;
        originalCopManagerUpdate_(manager);

        if (playerPursuitRequestInFlightVehicle_) {
            InterlockedCompareExchangePointer(
                &pendingPursuitPlayerVehicle_,
                nullptr,
                playerPursuitRequestInFlightVehicle_);
        }
        playerPursuitRequestInFlightVehicle_ = nullptr;
        if (IsReadable(policePlayerVehicle_)) {
            SynchronizePolicePlayerPursuit(
                policePlayerVehicle_,
                GetTickCount());
        }
        SynchronizePoliceRadioContext();
        SynchronizePlayerPursuitSight();
    }


    void OnMinimapTick(
        void* self, void* player) {
        insideMinimapTick_ = true;
        originalMinimapTick_(self, player);

        // Keep the native local-player route intact. HudMinimap owns dedicated
        // PLAYERCARINDICATOR objects at +0x90/+0x94; they are not part of the
        // generic AI-cop marker array. Recolor those objects after the stock
        // tick instead of trying to route PlayerCar through an AI marker slot.
        ApplyPolicePlayerMinimapStyle(self);
        insideMinimapTick_ = false;
    }

    bool OnBuildVehicleAudioSnapshot(
        game::ActiveVehicleAudioComponent* component,
        game::VehicleAudioSnapshot* snapshot) {
        const bool built =
            originalBuildVehicleAudioSnapshot_(component, snapshot);
        if (!sirenHookHitLogged_) {
            DebugWrite("final vehicle audio snapshot hook is receiving frames");
            sirenHookHitLogged_ = true;
        }

        if (!built || !policeSirenEnabled_ ||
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
            policeMode ? activePlayerSimable : playerSirenSimable_;
        if (!sirenOwnerSimable ||
            vehicle->Simable() != sirenOwnerSimable) {
            return built;
        }

        // Explicitly write the native off sentinel after gameplay. In this
        // executable, zero is still an active siren mode; only -1 makes
        // CARSFX_Siren destroy its AudioVoice and stop the entire 0x61A8
        // event.
        snapshot->SirenMode() =
            policeMode ? liveSirenState_ : kNativeSirenOff;
        if (!sirenStateAppliedLogged_) {
            DebugWrite("final player siren mode committed to audio snapshot");
            sirenStateAppliedLogged_ = true;
        }
        return built;
    }

    void OnInitializeCarSfxContainer(
        void* self, std::uint32_t componentMask) {
        originalInitializeCarSfxContainer_(self, componentMask);
        if (!IsReadable(
                self, game::CarSfxContainer::MinimumReadableSize)) {
            return;
        }
        const LONG sequence =
            InterlockedIncrement(&carSfxContainerRecordIndex_);
        InterlockedExchangePointer(
            reinterpret_cast<void* volatile*>(
                &recentCarSfxContainers_[
                    static_cast<unsigned>(sequence) %
                    (sizeof(recentCarSfxContainers_) /
                     sizeof(recentCarSfxContainers_[0]))]),
            self);
    }

    void OnCarSfxSirenBind(void* self, void* owner) {
        originalCarSfxSirenBind_(self, owner);
        auto* siren = static_cast<game::CarSfxSiren*>(self);
        auto* container = static_cast<game::CarSfxContainer*>(owner);
        if (!IsReadable(siren, game::CarSfxSiren::Size) ||
            !IsReadable(
                container,
                game::CarSfxContainer::MinimumReadableSize)) {
            return;
        }
        InterlockedIncrement(&carSfxSirenBindCount_);

        // Capture the player controller after the native bind. In the
        // supported executable the live PlayerCar container has owner type 2,
        // while its VehicleAudioState has type 0. BindCarSfxSiren already
        // populates ActiveOwner for owner types 2, 3, 4, 5 and 12, so preserve
        // that native relationship instead of overwriting it here.
        auto* context = container->Context();
        auto* audioState = container->State();
        const bool isPlayerSiren =
            (IsReadable(context, 0x10u) && context->OwnerType() == 0) ||
            (IsReadable(
                 audioState,
                 game::VehicleAudioState::MinimumReadableSize) &&
             audioState->Type() == 0);
        if (!isPlayerSiren) return;
        if (!enabled_ || !policeSirenEnabled_) return;
        lastPlayerSirenController_ = siren;
        lastPlayerSirenOwner_ = container;
        if (!nativeSirenBindLogged_) {
            DebugWrite(
                "native player CARSFX_Siren bound before mixer initialization");
            nativeSirenBindLogged_ = true;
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

    void OnSetCopGoal(
        void* self, void* requestedTarget, void* requestedSimable) {
        void* playerVehicle = nullptr;
        void* playerSimable = nullptr;
        if (!PolicePlayerMode(&playerVehicle, &playerSimable)) {
            originalSetCopGoal_(self, requestedTarget, requestedSimable);
            return;
        }
        void* candidate = requestedSimable;
        if (!candidate) candidate = PursuitApi::TargetSimable(requestedTarget);
        if (candidate != playerSimable) {
            originalSetCopGoal_(self, requestedTarget, requestedSimable);
            return;
        }
        if (pursuitTargetCount_ == 0) {
            RefreshPursuitTargets(playerVehicle, playerSimable);
        }
        auto* ai = static_cast<std::uint8_t*>(self) -
            game::layout::AiCopPursuitInterfaceDelta;
        auto* replacement =
            VehicleApi::IsPoliceAi(ai)
                ? SelectBalancedTarget(VehicleApi::AiVehicle(ai))
                : FindPursuitTarget(SelectStableRacer(playerVehicle));
        if (replacement) {
            ++replacement->assignedCops;
            originalSetCopGoal_(
                self, nullptr, replacement->simable);
        } else {
            ClearLegacyPersonalTarget(self);
        }
    }

    void OnScriptSpawnCop(
        void* requestedElement, const char* vehicleName,
        bool inPursuit, bool roadBlock) {
        void* playerVehicle = nullptr;
        void* playerSimable = nullptr;
        if (PolicePlayerMode(&playerVehicle, &playerSimable) &&
            requestedElement == playerSimable) {
            void* racer = SelectStableRacer(playerVehicle);
            if (racer) requestedElement = racer;
        }
        originalScriptSpawnCop_(
            requestedElement, vehicleName, inPursuit, roadBlock);
    }

    int OnNotifyRaceFinished(void* racerSimable) {
        if (!originalNotifyRaceFinished_) return 0;
        if (policeRaceResolutionInProgress_) {
            return originalNotifyRaceFinished_(
                racerSimable);
        }

        void* playerSimable = nullptr;
        const bool policePlayer =
            PolicePlayerMode(nullptr, &playerSimable);
        if (policePlayer &&
            racerSimable == playerSimable &&
            PoliceArrestRaceActive()) {
            // Crossing the finish line is not a police victory. Leave the
            // participant and its timers alive; the objective controller will
            // call this same native function after every opponent is arrested,
            // or when an opponent escapes and the police side loses.
            if (!policeRaceFinishSuppressionLogged_) {
                DebugWrite(
                    "ignored PlayerCar finish line in police race; "
                    "arrest objective remains active");
                policeRaceFinishSuppressionLogged_ = true;
            }
            return 0;
        }

        const bool policeOpponentFinished =
            policePlayer &&
            PoliceArrestRaceActive() &&
            IsRaceOpponent(
                racerSimable, playerSimable);
        void* const eventIdentity =
            policeOpponentFinished
                ? RaceParameters()
                : nullptr;
        const int result =
            originalNotifyRaceFinished_(
                racerSimable);
        if (policeOpponentFinished &&
            eventIdentity) {
            if (LatchPoliceRaceFinishedOpponent(
                    eventIdentity,
                    racerSimable)) {
                char line[224]{};
                wsprintfA(
                    line,
                    "unbusted racer crossed the finish line; "
                    "removed from police targets: "
                    "event=%p racer=%p finished=%ld",
                    eventIdentity, racerSimable,
                    policeRaceFinishedOpponentCount_);
                DebugWrite(line);
            }
        }
        return result;
    }

    bool InstallNotifyRaceFinishedDetour() {
        if (notifyRaceFinishedHookInstalled_) {
            return true;
        }
        auto* getRaceType =
            reinterpret_cast<std::uint8_t*>(
                Rebase(
                    game::address::function::
                        GetRaceType));
        if (!IsReadable(
                getRaceType,
                sizeof(kExpectedGetRaceTypePrologue)) ||
            std::memcmp(
                getRaceType,
                kExpectedGetRaceTypePrologue,
                sizeof(kExpectedGetRaceTypePrologue)) != 0) {
            DebugWrite(
                "race type resolver signature mismatch; "
                "police Sprint/Circuit rules disabled");
            return false;
        }

        auto* target =
            reinterpret_cast<std::uint8_t*>(
                Rebase(
                    game::address::function::
                        NotifyRaceFinished));
        constexpr std::size_t stolenSize =
            sizeof(kExpectedNotifyRaceFinishedPrologue);
        if (!IsReadable(target, stolenSize) ||
            std::memcmp(
                target,
                kExpectedNotifyRaceFinishedPrologue,
                stolenSize) != 0) {
            DebugWrite(
                "NotifyRaceFinished signature mismatch; "
                "police race finish rules disabled");
            return false;
        }

        auto* trampoline =
            static_cast<std::uint8_t*>(VirtualAlloc(
                nullptr, stolenSize + 5,
                MEM_COMMIT | MEM_RESERVE,
                PAGE_EXECUTE_READWRITE));
        if (!trampoline) return false;
        std::memcpy(
            trampoline, target, stolenSize);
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
        notifyRaceFinishedTrampoline_ = trampoline;
        originalNotifyRaceFinished_ =
            reinterpret_cast<NotifyRaceFinishedFn>(
                trampoline);

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                target, stolenSize,
                PAGE_EXECUTE_READWRITE,
                &oldProtect)) {
            originalNotifyRaceFinished_ = nullptr;
            notifyRaceFinishedTrampoline_ = nullptr;
            VirtualFree(
                trampoline, 0, MEM_RELEASE);
            return false;
        }
        target[0] = 0xE9;
        const std::int32_t jumpToHook =
            static_cast<std::int32_t>(
                reinterpret_cast<std::intptr_t>(
                    &HookNotifyRaceFinished) -
                reinterpret_cast<std::intptr_t>(
                    target + 5));
        std::memcpy(
            target + 1, &jumpToHook,
            sizeof(jumpToHook));
        for (std::size_t index = 5;
             index < stolenSize;
             ++index) {
            target[index] = 0x90;
        }
        DWORD ignored = 0;
        VirtualProtect(
            target, stolenSize,
            oldProtect, &ignored);
        FlushInstructionCache(
            GetCurrentProcess(), target,
            stolenSize);

        notifyRaceFinishedHookInstalled_ = true;
        DebugWrite(
            "police Sprint/Circuit finish-rule hook installed");
        return true;
    }

    bool InstallScriptSpawnCopDetour() {
        if (scriptSpawnCopHookInstalled_) return true;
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
        scriptSpawnCopTrampoline_ = trampoline;
        originalScriptSpawnCop_ =
            reinterpret_cast<ScriptSpawnCopFn>(trampoline);

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                target, stolenSize, PAGE_EXECUTE_READWRITE,
                &oldProtect)) {
            originalScriptSpawnCop_ = nullptr;
            scriptSpawnCopTrampoline_ = nullptr;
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

        scriptSpawnCopHookInstalled_ = true;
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
        setCopGoalTrampoline_ = trampoline;
        originalSetCopGoal_ = reinterpret_cast<SetCopGoalFn>(trampoline);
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
        originalHudTick_ = reinterpret_cast<HudTickFn>(*slot);
        *slot = reinterpret_cast<void*>(&HookHudTick);
        DWORD ignored = 0;
        VirtualProtect(slot, sizeof(void*), oldProtect, &ignored);
        FlushInstructionCache(GetCurrentProcess(), slot, sizeof(void*));
        DebugWrite("HUD pursuit controller hook installed");
        return true;
    }

    bool InstallMinimapTickHook() {
        if (minimapHookInstalled_) return true;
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
        originalMinimapTick_ =
            reinterpret_cast<MinimapTickFn>(*slot);
        *slot = reinterpret_cast<void*>(&HookMinimapTick);
        DWORD ignored = 0;
        VirtualProtect(
            slot, sizeof(void*), oldProtect, &ignored);
        FlushInstructionCache(
            GetCurrentProcess(), slot, sizeof(void*));
        minimapHookInstalled_ = true;
        DebugWrite(
            "police-player patrol minimap hook installed");
        return true;
    }

    bool InstallFindInterfaceHook() {
        if (findInterfaceHookInstalled_) return true;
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
        pursuitAiInterfaceHandle_ =
            getHandle ? getHandle() : nullptr;
        const auto getAttachableHandle =
            reinterpret_cast<GetInterfaceHandleFn>(
                Rebase(
                    game::address::function::
                        GetAttachableInterfaceHandle));
        attachableInterfaceHandle_ =
            getAttachableHandle
                ? getAttachableHandle()
                : nullptr;
        const auto getPerpetratorHandle =
            reinterpret_cast<GetInterfaceHandleFn>(
                Rebase(
                    game::address::function::
                        GetPerpetratorInterfaceHandle));
        perpetratorInterfaceHandle_ =
            getPerpetratorHandle
                ? getPerpetratorHandle()
                : nullptr;
        if (!pursuitAiInterfaceHandle_ ||
            !attachableInterfaceHandle_ ||
            !perpetratorInterfaceHandle_) {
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
        findInterfaceTrampoline_ = trampoline;
        originalFindInterface_ =
            reinterpret_cast<FindInterfaceFn>(
                trampoline);

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                target, stolenSize,
                PAGE_EXECUTE_READWRITE,
                &oldProtect)) {
            originalFindInterface_ = nullptr;
            findInterfaceTrampoline_ = nullptr;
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

        findInterfaceHookInstalled_ = true;
        DebugWrite(
            "player vehicle police-role interface adapters installed");
        return true;
    }


    void WriteRelativeJump(
        std::uint8_t* instruction, const void* destination) {
        cpa::CodePatcher::WriteRelativeJump(instruction, destination);
    }

    bool InstallCopManagerAddVehicleHook() {
        if (copManagerAddVehicleHookInstalled_) return true;
        auto* target = reinterpret_cast<std::uint8_t*>(
            Rebase(
                game::address::callsite::
                    CopManagerAddVehicle));
        constexpr std::size_t patchedSize =
            sizeof(kExpectedCopManagerAddVehicleCallsite);
        if (!IsReadable(target, 8) ||
            std::memcmp(
                target,
                kExpectedCopManagerAddVehicleCallsite,
                patchedSize) != 0 ||
            target[5] != 0xFF ||
            target[6] != 0x50 ||
            target[7] != 0x78) {
            DebugWrite(
                "AICopManager pursuit creation mismatch; "
                "AICopManager AddVehicle synchronization disabled");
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

        copManagerAddVehicleStub_ = stub;
        copManagerAddVehicleHookInstalled_ = true;
        DebugWrite(
            "AICopManager AddVehicle callsite synchronization installed");
        return true;
    }

    bool InstallCopManagerUpdateHook() {
        if (copManagerUpdateHookInstalled_) return true;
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
        copManagerUpdateTrampoline_ = trampoline;
        originalCopManagerUpdate_ =
            reinterpret_cast<CopManagerUpdateFn>(trampoline);

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                target, stolenSize, PAGE_EXECUTE_READWRITE,
                &oldProtect)) {
            originalCopManagerUpdate_ = nullptr;
            copManagerUpdateTrampoline_ = nullptr;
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

        copManagerUpdateHookInstalled_ = true;
        DebugWrite(
            "late AICopManager pursuit-request broker installed");
        return true;
    }

    bool InstallSoundAiSyncPursuitHook() {
        if (soundAiSyncPursuitHookInstalled_) return true;
        auto* call = reinterpret_cast<std::uint8_t*>(
            Rebase(
                game::address::callsite::
                    SoundAiSyncPursuit));
        constexpr std::size_t callSize =
            sizeof(kExpectedSoundAiSyncPursuitCall);
        if (!IsReadable(call, callSize) ||
            std::memcmp(
                call,
                kExpectedSoundAiSyncPursuitCall,
                callSize) != 0) {
            DebugWrite(
                "SoundAI SyncPursuit call mismatch; "
                "native police radio disabled");
            return false;
        }

        originalSoundAiSyncPursuit_ =
            reinterpret_cast<SoundAiSyncPursuitFn>(
                Rebase(
                    game::address::function::
                        SoundAiSyncPursuit));
        if (!cpa::GameMemory::IsExecutableAddress(
                reinterpret_cast<void*>(
                    originalSoundAiSyncPursuit_))) {
            originalSoundAiSyncPursuit_ = nullptr;
            return false;
        }

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                call, callSize,
                PAGE_EXECUTE_READWRITE,
                &oldProtect)) {
            originalSoundAiSyncPursuit_ = nullptr;
            return false;
        }
        const std::int32_t displacement =
            static_cast<std::int32_t>(
                reinterpret_cast<std::intptr_t>(
                    &HookSoundAiSyncPursuit) -
                reinterpret_cast<std::intptr_t>(
                    call + callSize));
        call[0] = 0xE8;
        std::memcpy(
            call + 1, &displacement,
            sizeof(displacement));
        DWORD ignored = 0;
        VirtualProtect(
            call, callSize, oldProtect, &ignored);
        FlushInstructionCache(
            GetCurrentProcess(), call, callSize);

        soundAiSyncPursuitHookInstalled_ = true;
        DebugWrite(
            "native SoundAI police-radio pursuit bridge installed");
        return true;
    }

    bool InstallFinalAudioSnapshotHook() {
        if (finalAudioSnapshotHookInstalled_) return true;
        if (!policeSirenEnabled_) {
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

        originalBuildVehicleAudioSnapshot_ =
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

        finalAudioSnapshotHookInstalled_ = true;
        DebugWrite("final player siren audio snapshot hook installed");
        return true;
    }

    bool InstallSoundControlFlagHook() {
        if (soundControlFlagHookInstalled_) return true;
        if (!policeSirenEnabled_) return true;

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
        setSoundControlFlagTrampoline_ = trampoline;
        originalSetSoundControlFlag_ =
            reinterpret_cast<SetSoundControlFlagFn>(trampoline);

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                target, stolenSize, PAGE_EXECUTE_READWRITE,
                &oldProtect)) {
            originalSetSoundControlFlag_ = nullptr;
            setSoundControlFlagTrampoline_ = nullptr;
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

        soundControlFlagHookInstalled_ = true;
        DebugWrite("sound-control pause transition hook installed");
        return true;
    }

    bool InstallCarSfxSirenBindHook() {
        if (carSfxBindHookInstalled_) return true;
        if (!policeSirenEnabled_) return true;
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
        originalCarSfxSirenBind_ = reinterpret_cast<CarSfxBindFn>(*slot);
        *slot = reinterpret_cast<void*>(&HookCarSfxSirenBind);
        DWORD ignored = 0;
        VirtualProtect(slot, sizeof(void*), oldProtect, &ignored);
        FlushInstructionCache(GetCurrentProcess(), slot, sizeof(void*));
        carSfxBindHookInstalled_ = true;
        DebugWrite("CARSFX_Siren player binding hook installed");
        return true;
    }

    bool InstallCarSfxContainerRecorderHook() {
        if (carSfxContainerHookInstalled_ || !policeSirenEnabled_) return true;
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
        carSfxContainerTrampoline_ = trampoline;
        originalInitializeCarSfxContainer_ =
            reinterpret_cast<InitializeCarSfxContainerFn>(trampoline);

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                target, stolenSize, PAGE_EXECUTE_READWRITE, &oldProtect)) {
            originalInitializeCarSfxContainer_ = nullptr;
            carSfxContainerTrampoline_ = nullptr;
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

        carSfxContainerHookInstalled_ = true;
        DebugWrite("CARSFX completed-container recorder hook installed");
        return true;
    }

    void LoadConfiguration() {
        const cpa::Settings settings = cpa::SettingsLoader::Load();
        enabled_ = settings.general.enabled;
        requirePursuitRaces_ = settings.general.requirePursuitRaces;
        debugLog_ = settings.general.debugLog;
        ignoreTrackBarriers_ = settings.general.ignoreTrackBarriers;
        showTargetInfo_ = settings.general.showTargetInfo;
        debugTargetOverlay_ = settings.general.debugTargetOverlay;
        retargetIntervalMs_ = settings.general.retargetIntervalMs;

        speedDetectionEnabled_ = settings.speedDetection.enabled;
        speedLimitMetersPerSecond_ =
            settings.speedDetection.speedLimitMetersPerSecond;
        detectionRangeMeters_ = settings.speedDetection.rangeMeters;
        detectionFovCosine_ = settings.speedDetection.fieldOfViewCosine;
        detectionConfirmationMs_ = settings.speedDetection.confirmationMs;
        pursuitRequestCooldownMs_ =
            settings.speedDetection.requestCooldownMs;

        policeSirenEnabled_ = settings.siren.enabled;
        sirenOnState_ = settings.siren.activeState;
        // CARSFX_Siren uses -1 as its only inactive mode. Starting at the
        // configured on-state creates a hidden voice before the first pursuit
        // and lets its layered event survive across later activations.
        liveSirenState_ = kNativeSirenOff;
        sirenVolumePercent_ = settings.siren.volumePercent;
        policeBullhornEnabled_ = settings.bullhorn.enabled;
        bullhornRangeMeters_ = settings.bullhorn.rangeMeters;
        bullhornInitialDelayMs_ =
            settings.bullhorn.initialDelayMs;
        bullhornRepeatIntervalMs_ =
            settings.bullhorn.repeatIntervalMs;
        policeBullhorn_.Configure(
            bullhornInitialDelayMs_,
            bullhornRepeatIntervalMs_);
        reworkPursuitRacesEnabled_ = settings.reworkPursuitRacesEnabled;
        for (std::size_t index = 0;
             index < settings.abilityKeys.size();
             ++index) {
            abilityKeys_[index].configuredKey =
                settings.abilityKeys[index];
        }
    }

    DWORD InitializeRuntime() {
        cpa::GameMemory::Initialize(GetModuleHandleA(nullptr));
        LoadConfiguration();
        DebugWrite(kBuildId);
        if (!enabled_) {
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
        if (!enabled_) {
            DebugWrite("disabled in CopPlayerAlly.ini");
            return 0;
        }
        InstallCarSfxSirenBindHook();
        InstallCarSfxContainerRecorderHook();
        if (!InstallFindInterfaceHook()) return 0;
        if (!InstallCopManagerUpdateHook()) return 0;
        if (!InstallCopManagerAddVehicleHook()) return 0;
        InstallSoundAiSyncPursuitHook();
        DebugWrite(
            "direct PlayerCar native police-pursuit architecture enabled");
        if (!InstallHudTickHook()) return 0;
        InstallMinimapTickHook();
        InstallFinalAudioSnapshotHook();
        InstallSoundControlFlagHook();
        InstallNotifyRaceFinishedDetour();
        // The HUD vtable signature above identifies the supported executable.
        // Other ASI mods may already detour the barrier functions, so requiring
        // their original first bytes would incorrectly disable interoperability.
        barrierFunctionsSupported_ =
            IsReadable(
                reinterpret_cast<void*>(
                    Rebase(game::address::function::EnableTrackBarriers)),
                1) &&
            IsReadable(
                reinterpret_cast<void*>(
                    Rebase(game::address::function::DisableTrackBarriers)),
                1);
        if (ignoreTrackBarriers_ && !barrierFunctionsSupported_) {
            DebugWrite("barrier functions unavailable; track-barrier bypass disabled");
        }
        InstallSetCopGoalDetour();
        InstallScriptSpawnCopDetour();
        return 0;
    }

};

}  // namespace

DWORD WINAPI cpa::InitializePlugin(void*) {
    return CopPlayerAllyPlugin::Instance().Initialize();
}
