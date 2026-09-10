#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "audio/police_siren.hpp"
#include "audio/police_pursuit_music.hpp"
#include "audio/siren_math.hpp"
#include "campaign/police_fleet.hpp"
#include "core/code_patch.hpp"
#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "core/logger.hpp"
#include "core/settings.hpp"
#include "features/police_abilities.hpp"
#include "hooks/game_hooks.hpp"
#include "hooks/police_hook_state.hpp"
#include "hud/police_hud.hpp"
#include "nfs/cop_manager.hpp"
#include "nfs/executable_profile.hpp"
#include "nfs/frontend_career.hpp"
#include "nfs/freeroam_racers.hpp"
#include "nfs/frontend_dialog.hpp"
#include "nfs/icon_scroller_menu_framework.hpp"
#include "nfs/game_memory.hpp"
#include "nfs/hud_minimap.hpp"
#include "nfs/hud_widgets.hpp"
#include "nfs/interactive_music.hpp"
#include "nfs/perpetrator.hpp"
#include "nfs/police_career_menu.hpp"
#include "nfs/police_career_profile.hpp"
#include "nfs/police_garage.hpp"
#include "nfs/pursuit.hpp"
#include "nfs/race_status.hpp"
#include "nfs/vehicle.hpp"
#include "player/police_player.hpp"
#include "pursuit/police_bullhorn_controller.hpp"
#include "pursuit/police_player_session.hpp"
#include "pursuit/police_pursuit_continuation.hpp"
#include "pursuit/police_radio_controller.hpp"
#include "pursuit/police_suspect_observation_controller.hpp"
#include "pursuit/police_pursuit_request_target.hpp"
#include "pursuit/police_unit_sound_registration.hpp"
#include "pursuit/player_attachable.hpp"
#include "pursuit/player_pursuit_ai.hpp"
#include "pursuit/police_pursuit.hpp"
#include "pursuit/racer_heat_controller.hpp"
#include "pursuit/pursuit_target.hpp"
#include "race/police_race.hpp"
#include "race/police_race_controller.hpp"
#include "resources/lzc_resource_loader.hpp"
#include "runtime/police_configuration.hpp"
#include "runtime/police_player_lifecycle.hpp"
#include "runtime/police_world.hpp"
#include "plugin.hpp"

namespace {

using namespace cpa::profile;
using namespace cpa::hooks;

constexpr int kNativeSirenOff = -1;
constexpr DWORD kSpeedingTargetLostGraceMs = 1500;
constexpr float kCloseRangeDetectionMeters = 20.0f;
constexpr float kKilometersPerHourPerMeterPerSecond = 3.6f;
constexpr int kMaxRaceEntries = 16;
constexpr int kMaxActiveVehicleComponents = 128;
constexpr DWORD kPursuitJoinFailureHudMs = 2500;
constexpr DWORD kPursuitTelemetryRefreshMs = 2000;
constexpr int kPoliceRaceMinimumAiPolice = 3;
constexpr DWORD kBustedVehicleForceStopRefreshMs = 500;
constexpr DWORD kTargetSwitchRequestTimeoutMs = 3000;
constexpr DWORD kLostVisualHandoffSuppressionMs = 5000;
constexpr DWORD kBackupFallbackRetryMs = 1500;
constexpr int kBackupFallbackMaximumAttempts = 4;
constexpr DWORD kPursuitContinuationResolveTimeoutMs = 12000;
constexpr float kPursuitContinuationResolveRangeMeters = 350.0f;
constexpr std::uint32_t kStableFreeRoamTargetRefreshes = 2;
constexpr int kMaximumAutomaticallyAssignedCopsPerTarget = 2;

using cpa::PoliceRaceController;
using cpa::PoliceCampaignResult;
using cpa::PoliceFleetProgression;
using cpa::PoliceRaceMode;
using cpa::PoliceRaceOutcome;
using cpa::PoliceRacePursuitState;
using cpa::PoliceRaceRoster;
using cpa::CPoliceHUD;
using cpa::CPolicePlayer;
using cpa::CPolicePursuit;
using cpa::CPolicePursuitContinuation;
using cpa::CPoliceRace;
using cpa::CRacerHeatController;
using cpa::CLzcResourceLoader;
using cpa::CPoliceSiren;
using cpa::SPoliceConfiguration;
using cpa::SPoliceHUDPanelModel;
using cpa::CPolicePlayerLifecycle;
using cpa::SPolicePlayerCoreCapabilities;
using cpa::SPolicePlayerFrameContext;
using cpa::SPoliceHookState;
using cpa::SPoliceWorld;
using cpa::EPolicePursuitTransitionReason;
using cpa::EPursuitTargetSource;
using PursuitTargetContext = cpa::PursuitTarget;
using cpa::Vector3;
using cpa::nfs::PursuitStatus;
using cpa::nfs::CAIPursuit;
using cpa::nfs::CHudMinimap;
using cpa::nfs::CHudWidgetArray;
using cpa::nfs::CInteractiveMusicFlow;
using cpa::nfs::CFrontendCareer;
using cpa::nfs::CFrontendDialog;
using cpa::nfs::CMainMenuFramework;
using cpa::nfs::CPoliceCareerMenu;
using cpa::nfs::CPoliceCareerProfile;
using cpa::nfs::CIconScrollerMenuFramework;
using cpa::nfs::SoundAiFacade;
using cpa::nfs::CAICopManager;
using cpa::nfs::CAIVehicle;
using cpa::nfs::CRaceStatus;
using cpa::nfs::CSimable;
using cpa::nfs::CIVehicle;
using PursuitApi = cpa::nfs::PursuitFacade;
using VehicleApi = cpa::nfs::VehicleFacade;

class CCopPlayerAlly final {
public:
    static CCopPlayerAlly& Instance() {
        static CCopPlayerAlly instance;
        return instance;
    }

    DWORD Initialize() {
        return InitializeRuntime();
    }

private:
    CCopPlayerAlly() = default;
    CCopPlayerAlly(const CCopPlayerAlly&) = delete;
    CCopPlayerAlly& operator=(const CCopPlayerAlly&) = delete;

    void DebugWrite(const char* message) {
        cpa::Logger::Write(message, m_config.m_bDebugLog);
    }

    static void LogMessage(const char* message) {
        Instance().DebugWrite(message);
    }

    static bool EnsurePoliceCareerIconResource() {
        return Instance().m_lzcResourceLoaderInstalled &&
            Instance().m_lzcResourceLoader.
                EnsurePoliceCareerIconQueued();
    }

    static void OnPoliceCareerIconResourceReady() {
        Instance().m_policeCareerMenu.OnIconResourceReady();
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

    static void* CPA_FASTCALL HookHudPackageLoad(
        void* manager, void*, const char* packageName,
        std::uint32_t category) {
        return Instance().OnHudPackageLoad(
            manager, packageName, category);
    }

    static bool CPA_FASTCALL HookFEPackageStartup(
        void* package, void*, void* gameInterface) {
        return Instance().OnFEPackageStartup(
            package, gameInterface);
    }

    static void CPA_THISCALL HookCarSelectRefresh(
        void* self) {
        Instance().OnCarSelectRefresh(self);
    }

    static void CPA_FASTCALL HookCarSelectNotify(
        void* self, void*, std::uint32_t message,
        void* object, std::uint32_t param1,
        std::uint32_t param2) {
        Instance().OnCarSelectNotify(
            self, message, object,
            param1, param2);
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

    static int CPA_THISCALL HookPursuitSupportRequest(
        void* pursuit) {
        return Instance().OnPursuitSupportRequest(pursuit);
    }

    static void CPA_THISCALL HookSoundAiSyncPursuit(void* soundAi) {
        Instance().OnSoundAiSyncPursuit(soundAi);
    }

    static void CPA_THISCALL HookSoundAiUpdateVoiceActors(void* soundAi) {
        Instance().OnSoundAiUpdateVoiceActors(soundAi);
    }

    static void CPA_THISCALL HookSoundAiUpdatePoliceVehicles(
        void* soundAi) {
        Instance().OnSoundAiUpdatePoliceVehicles(soundAi);
    }

    static void CPA_THISCALL HookMusicFlowSetControl(
        void* musicFlow, const void* message) {
        Instance().OnMusicFlowSetControl(
            musicFlow, message);
    }

    static void CPA_THISCALL HookMusicFlowStopInteractive(
        void* musicFlow) {
        Instance().OnMusicFlowStopInteractive(musicFlow);
    }

    static void CPA_THISCALL HookMusicFlowStartLicensed(
        void* musicFlow, std::uint32_t eventId) {
        Instance().OnMusicFlowStartLicensed(
            musicFlow, eventId);
    }

    static void CPA_THISCALL HookEaxCopLostVisual(void* eaxCop) {
        Instance().OnEaxCopLostVisual(eaxCop);
    }

    static void CPA_THISCALL HookMinimapTick(
        void* self, void* player) {
        Instance().OnMinimapTick(self, player);
    }

    static void CPA_THISCALL HookRacerBustedUpdateRanks(void* nativeStatus) {
        // Race -> freeroam can leave racers in GRaceStatus after its parameters
        // are cleared. Native 0x005FDEB5 dereferences those parameters unchecked.
        // This tail-jump hook runs AFTER native bust flags and timer updates;
        // returning still lets AIPursuit execute its native ForceStop call.
        if (!CRaceStatus(nativeStatus).GetParameters()) {
            Instance().DebugWrite(
                "racer busted: skipped race rank update without race parameters");
            return;
        }
        using UpdateRanksFn = void(CPA_THISCALL*)(void*);
        reinterpret_cast<UpdateRanksFn>(
            cpa::GameMemory::Rebase(
                game::address::function::RaceStatusUpdateRanks))(nativeStatus);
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

    static bool CameraBarrierFilterEnabled() {
        auto& self = Instance();
        return self.m_config.m_bIgnoreTrackBarriers &&
            self.m_barrierFilter.IsAppliedTo(cpa::nfs::CSimable(self.PlayerSimable()));
    }

    static void CPA_CDECL HookKnockoutRacer(void* racerSimable) {
        Instance().OnKnockoutRacer(racerSimable);
    }

    static int CPA_CDECL HookNotifyRaceFinished(
        void* racerSimable) {
        return Instance().OnNotifyRaceFinished(
            racerSimable);
    }

    // Gameplay subsystems. The plugin coordinates native hooks; each system
    // owns its own lifetime, state and invariants.
    SPoliceConfiguration m_config;
    SPoliceHookState m_hooks;
    SPoliceWorld m_world;
    cpa::nfs::CPlayerBarrierFilter m_barrierFilter;
    cpa::nfs::CFreeroamRacers m_freeroamRacers;
    CPolicePlayerLifecycle m_lifecycle;
    CPolicePlayer m_player{&LogMessage};
    CPolicePursuit m_pursuit;
    CPolicePursuitContinuation m_pursuitContinuation;
    CRacerHeatController m_racerHeat;
    CPoliceRace m_race;
    CPoliceHUD m_hud;
    CPoliceSiren m_siren;
    SoundAiFacade m_soundAi;
    CInteractiveMusicFlow m_interactiveMusic;
    CFrontendCareer m_frontendCareer;
    CMainMenuFramework m_mainMenuFramework;
    CPoliceCareerMenu m_policeCareerMenu;
    CPoliceCareerProfile m_policeCareerProfile;
    CIconScrollerMenuFramework m_iconScrollerMenuFramework;
    CLzcResourceLoader m_lzcResourceLoader;
    void* m_pendingPoliceHudManager = nullptr;
    std::uint32_t m_pendingPoliceHudCategory = 0x68u;
    bool m_lzcResourceLoaderInstalled = false;
    bool m_policeHudDeferredLogged = false;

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
        void* pursuit = m_pursuit.NativePursuit();
        if (!m_player.GetPursuitAI().inPursuit ||
            !PursuitApi::IsSupported(pursuit)) {
            return;
        }

        const bool playerObservation =
            m_player.GetPursuitAI().canSeeTarget;
        const CAIPursuit nativePursuit(pursuit);
        const bool nativeObservation =
            nativePursuit.IsPerpInSight();
        if (!playerObservation && !nativeObservation) {
            return;
        }

        // A normal AICop contributes its perception to this aggregate byte.
        // The player uses PlayerCar physics, so the stock AIPursuit update takes
        // a special local-player branch and never contributes that observation.
        // Mirror the complete positive-observation transaction. OnTask derives
        // mIsPerpInSight from mTimeSinceAnyCopSawPerp every tick, so writing
        // only the aggregate byte is immediately undone by native code.
        if (playerObservation &&
            !nativePursuit.ReportPerpSighted()) {
            return;
        }
        const bool restoredActiveChase =
            nativePursuit.RestoreActiveChaseFromPlayerSight();
        if (!m_player.GetDiagnostics().m_bPursuitSightSynchronized) {
            DebugWrite(
                "police-player target visibility synchronized with AIPursuit");
            m_player.GetDiagnostics().m_bPursuitSightSynchronized = true;
        }
        if (restoredActiveChase) {
            DebugWrite(
                "police-player sight restored native pursuit from cooldown to active chase");
        }
    }

    void LogPlayerPursuitTelemetry(DWORD now) {
        if (static_cast<LONG>(
                m_hud.GetState().m_dwNextTelemetry - now) > 0) {
            return;
        }
        m_hud.GetState().m_dwNextTelemetry =
            now + kPursuitTelemetryRefreshMs;

        void* pursuit = m_pursuit.NativePursuit();
        int vehicles = -1;
        int participants = -1;
        int sight = -1;
        int cooldown = -1;
        int cooldownRemainingMs = -1;
        int pursuitState = -1;
        int perpBusted = -1;
        int canShowBusted = -1;
        int arrestProgressPermille = -1;
        int liveCopCount = -1;
        int dispatchedHudCount = -1;
        int backupCountdownMs = -1;
        int managerRosterCount = -1;
        int managerActiveCount = -1;
        int managerMaximumCount = -1;
        int managerSupportRequest = -1;
        int soundPursuitState = -1;
        int soundNearestCopDecimeters = -1;
        int soundObservationCount = -1;
        int soundPerpSpeedMph = -1;
        void* soundAi = nullptr;
        void* managerSupportPursuit = nullptr;
        const CAICopManager manager(CopManager());
        managerActiveCount = manager.GetActivePoliceCount();
        managerMaximumCount = manager.GetMaximumPoliceCount();
        managerSupportRequest = manager.GetSupportRequestCount();
        managerSupportPursuit = manager.GetSupportRequestPursuit();
        ReadCopManagerPoliceRoster(
            manager.GetNativeObject(), nullptr, nullptr,
            &managerRosterCount);
        const bool rosterContainsPlayer =
            IsVehicleInCopManagerPoliceRoster(
                manager.GetNativeObject(),
                m_pursuit.RegisteredVehicle(),
                nullptr);
        const auto soundState = SoundAiFacade().ReadRuntimeState(
            m_player.GetSoundRegistration().Activity());
        if (soundState.readable &&
            IsReadable(
                soundState.primary,
                game::layout::SoundAiPursuitState +
                    sizeof(int))) {
            soundAi = soundState.primary;
            soundPursuitState = soundState.pursuitState;
            soundNearestCopDecimeters = static_cast<int>(
                game::Field<float>(
                    soundAi,
                    game::layout::SoundAiNearestCopDistance) *
                10.0f);
            soundObservationCount = game::Field<std::uint16_t>(
                soundAi,
                game::layout::SoundAiCopObservationCount);
            soundPerpSpeedMph = static_cast<int>(
                game::Field<float>(
                    soundAi,
                    game::layout::SoundAiPerpSpeedMph));
        }
        void* nativeTarget = nullptr;
        if (PursuitApi::IsSupported(pursuit)) {
            if (IsReadable(
                    pursuit,
                    game::layout::PursuitNativePoliceCount +
                        sizeof(int))) {
                vehicles = PursuitApi::CopCount(pursuit);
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
            liveCopCount = PursuitApi::CopCount(pursuit);
            dispatchedHudCount =
                PursuitApi::HudUnitCount(pursuit);
            backupCountdownMs = static_cast<int>(
                BackupCountdownSeconds(
                    pursuit, now) * 1000.0f);
        }

        char line[896]{};
        wsprintfA(
            line,
            "pursuit memory: pursuit=%p target=%p focus=%p "
            "vehicles=%ld participants=%ld sight=%ld cooldown=%ld "
            "cooldownRemainingMs=%ld state=%ld perpBusted=%ld "
            "liveCops=%ld dispatchedHud=%ld backupCountdownMs=%ld "
            "adapterPursuit=%ld "
            "canSee=%ld engaged=%ld bustAllowed=%ld "
            "arrestProgressPermille=%ld managerRoster=%ld "
            "managerActive=%ld managerMaximum=%ld "
            "managerSupport=%ld/%p "
            "sound=%p soundState=%ld nearestCopDm=%ld "
            "observations=%ld perpSpeedMph=%ld "
            "rosterContainsPlayer=%ld "
            "minimapPass=%ld",
            pursuit, nativeTarget, m_pursuit.FocusTarget(),
            vehicles, participants, sight, cooldown,
            cooldownRemainingMs, pursuitState, perpBusted,
            liveCopCount, dispatchedHudCount,
            backupCountdownMs,
            m_player.GetPursuitAI().inPursuit ? 1 : 0,
            m_player.GetPursuitAI().canSeeTarget ? 1 : 0,
            m_player.GetPursuitAI().withinEngagementRadius ? 1 : 0,
            canShowBusted, arrestProgressPermille,
            managerRosterCount,
            managerActiveCount, managerMaximumCount,
            managerSupportRequest, managerSupportPursuit,
            soundAi, soundPursuitState,
            soundNearestCopDecimeters,
            soundObservationCount, soundPerpSpeedMph,
            rosterContainsPlayer ? 1 : 0,
            m_world.m_bInsideMinimapTick ? 1 : 0);
        DebugWrite(line);
    }

    void DetachPlayerFromPursuit(
        bool preserveTargetSwitch = false) {
        m_player.GetPursuitAI().SetNativePursuitRetention(false);
        if (!preserveTargetSwitch) {
            m_pursuit.GetTargetSelector().CancelSwitch();
        }
        void* pursuit = m_pursuit.NativePursuit();
        void* playerVehicle =
            IsReadable(m_pursuit.RegisteredVehicle())
                ? m_pursuit.RegisteredVehicle()
                : m_player.GetVehicle();
        void* playerAi =
            IsReadable(playerVehicle)
                ? VehicleApi::Ai(playerVehicle)
                : nullptr;
        if (PursuitApi::IsSupported(pursuit)) {
            if (CAICopManager::Get().ClearSupportRequestIf(
                    pursuit)) {
                DebugWrite(
                    "cancelled native reinforcement request "
                    "before police-player pursuit detach");
            }
        }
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
        if (m_pursuit.PlayerTarget()) {
            Clear(m_pursuit.PlayerTarget());
        }
        m_pursuit.NativePursuit() = nullptr;
        m_pursuit.RegisteredVehicle() = nullptr;
        m_pursuit.GetSession().Reset();
        m_pursuit.NativeJoinFailed() = false;
        m_pursuit.JoinFailureUntil() = 0;
        m_player.GetPursuitAI().EndPursuit();
        m_player.GetDiagnostics().m_bPursuitSightSynchronized = false;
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

    void* PlayerSimable() {
        const auto getPlayer = reinterpret_cast<GetGameElementFn>(
            Rebase(game::address::function::GetPlayerGameElement));
        return getPlayer ? getPlayer(0) : nullptr;
    }

    bool RaceIsActive() {
        return CRaceStatus::Get().IsRacing();
    }

    void* RaceParameters() {
        return CRaceStatus::Get().GetParameters();
    }

    int CurrentRaceType() {
        return CRaceStatus::Get().GetRaceType();
    }

    bool PoliceArrestRaceActive() {
        // Callers establish police-player mode separately. Its race outcome
        // must not depend on Rework's pursuit-race switch: otherwise the
        // installed knockout/finish guards pass PlayerCar to the stock script
        // and the arrest objective never runs (pursuitRaces=0, require=1).
        // Keep protection and objective completion behind the same boundary.
        return RaceIsActive();
    }

    bool PolicePlayerDrivingSessionActive() {
        return CRaceStatus::Get().
            IsDrivingSessionActive();
    }

    bool PoliceRuntimeHooksActive() {
        return InterlockedCompareExchange(
                   &m_world.m_bPoliceRuntimeActive, 0L, 0L) != 0 &&
            m_lifecycle.IsRuntimeActive() &&
            PolicePlayerDrivingSessionActive();
    }

    void ResetPoliceBackupObservation() {
        m_world.m_pBackupPursuit = nullptr;
        m_world.m_bInitialSupportGranted = false;
        m_world.m_bBackupSpawnObserved = false;
        m_world.m_pPendingBackupPursuit = nullptr;
        m_world.m_dwBackupRequestSince = 0;
        m_world.m_dwBackupFallbackAttemptAt = 0;
        m_world.m_nBackupLiveUnitsAtRequest = 0;
        m_world.m_nBackupFallbackAttempts = 0;
    }

    void BeginBackupCountdown(
        void* pursuit, int liveUnits, DWORD now) {
        if (!PursuitApi::IsSupported(pursuit) ||
            m_world.m_pPendingBackupPursuit == pursuit) {
            return;
        }
        m_world.m_pPendingBackupPursuit = pursuit;
        m_world.m_dwBackupRequestSince = now;
        m_world.m_dwBackupFallbackAttemptAt =
            now + m_config.m_dwBackupArrivalMs;
        m_world.m_nBackupLiveUnitsAtRequest =
            liveUnits >= 0 ? liveUnits : 0;
        m_world.m_nBackupFallbackAttempts = 0;
    }

    void ResetPendingBackupCountdown() {
        m_world.m_pPendingBackupPursuit = nullptr;
        m_world.m_dwBackupRequestSince = 0;
        m_world.m_dwBackupFallbackAttemptAt = 0;
        m_world.m_nBackupLiveUnitsAtRequest = 0;
        m_world.m_nBackupFallbackAttempts = 0;
    }

    float BackupCountdownSeconds(
        void* pursuit, DWORD now) const {
        const CAIPursuit nativePursuit(pursuit);
        // IPursuit slot 70 returns a shared state timer (+21Ch). Only state 1
        // identifies a backup countdown; cooldown and initial-chase timers
        // must not be presented as arriving reinforcements.
        if (nativePursuit.GetStatus() == PursuitStatus::BackupRequested) {
            const float remaining = nativePursuit.GetBackupCountdownSeconds();
            if (std::isfinite(remaining) && remaining > 0.0f) {
                return remaining;
            }
        }
        // The initial support bridge can have no native wave countdown.
        // Its bounded deadline is a fallback, never a veto on later waves.
        if (!pursuit ||
            m_world.m_pPendingBackupPursuit != pursuit ||
            !m_world.m_dwBackupRequestSince ||
            !m_config.m_dwBackupArrivalMs) {
            return 0.0f;
        }
        const DWORD elapsed = static_cast<DWORD>(
            now - m_world.m_dwBackupRequestSince);
        if (elapsed >= m_config.m_dwBackupArrivalMs) {
            return 0.0f;
        }
        return static_cast<float>(
            m_config.m_dwBackupArrivalMs - elapsed) /
            1000.0f;
    }

    void AppendBackupCountdownToHudText(
        char* text, int textCapacity,
        void* pursuit, DWORD now) const {
        if (!text || textCapacity <= 1) return;
        const float remaining =
            BackupCountdownSeconds(pursuit, now);
        if (!std::isfinite(remaining) || remaining <= 0.0f) {
            return;
        }

        char suffix[24]{};
        wsprintfA(
            suffix,
            " - BACKUP %lds",
            static_cast<LONG>(std::ceil(remaining)));
        const int length = lstrlenA(text);
        if (length >= textCapacity - 1) return;
        lstrcpynA(
            text + length,
            suffix,
            textCapacity - length);
    }

    bool ReleasePoliceBackupCapacityLease() {
        if (!m_world.m_pBackupLeaseManager) {
            return true;
        }

        const CAICopManager manager(
            m_world.m_pBackupLeaseManager);
        if (!manager.IsValid()) {
            m_world.m_pBackupLeaseManager = nullptr;
            m_world.m_nBackupOriginalMaximum = -1;
            return true;
        }

        const int active = manager.GetActivePoliceCount();
        const int original =
            m_world.m_nBackupOriginalMaximum;
        if (active < 0 || original < 0) {
            return false;
        }

        // Never lower the ceiling below AI units that are still attached.
        // Inactive manager updates will retry after those units despawn.
        if (active > original) {
            return false;
        }
        if (!manager.SetMaximumPoliceCount(original)) {
            return false;
        }

        char line[160]{};
        wsprintfA(
            line,
            "police backup capacity restored: manager=%p maximum=%ld",
            manager.GetNativeObject(), original);
        DebugWrite(line);
        m_world.m_pBackupLeaseManager = nullptr;
        m_world.m_nBackupOriginalMaximum = -1;
        return true;
    }

    bool EnsurePoliceBackupCapacity(
        const CAICopManager& manager) {
        if (!manager.IsValid()) {
            return false;
        }

        void* nativeManager = manager.GetNativeObject();
        if (m_world.m_pBackupLeaseManager &&
            m_world.m_pBackupLeaseManager != nativeManager) {
            if (!ReleasePoliceBackupCapacityLease()) {
                return false;
            }
        }

        const int maximum = manager.GetMaximumPoliceCount();
        if (maximum < 0) {
            return false;
        }
        if (maximum >= kPoliceRaceMinimumAiPolice) {
            return true;
        }

        if (!m_world.m_pBackupLeaseManager) {
            m_world.m_pBackupLeaseManager = nativeManager;
            m_world.m_nBackupOriginalMaximum = maximum;
        }
        if (!manager.SetMaximumPoliceCount(
                kPoliceRaceMinimumAiPolice)) {
            m_world.m_pBackupLeaseManager = nullptr;
            m_world.m_nBackupOriginalMaximum = -1;
            return false;
        }

        char line[176]{};
        wsprintfA(
            line,
            "police backup capacity leased: manager=%p maximum=%ld->%ld",
            nativeManager, maximum,
            kPoliceRaceMinimumAiPolice);
        DebugWrite(line);
        return true;
    }

    bool DispatchPoliceBackupAtSafeTransform(
        void* targetSimable, int attempt) {
        if (!targetSimable ||
            !m_config.m_szBackupFallbackVehicle[0]) {
            return false;
        }

        auto** serviceSlot = reinterpret_cast<void**>(
            Rebase(game::address::global::CopSpawnService));
        if (!IsReadable(serviceSlot) ||
            !IsReadable(*serviceSlot)) {
            return false;
        }
        void* service = *serviceSlot;
        auto** table = *reinterpret_cast<void***>(service);
        if (table != reinterpret_cast<void**>(
                Rebase(game::address::vtable::CopSpawnService)) ||
            !IsReadable(
                table + game::slot::CopSpawnServiceReset,
                sizeof(void*))) {
            return false;
        }

        const auto reset = reinterpret_cast<CopSpawnServiceResetFn>(
            table[game::slot::CopSpawnServiceReset]);
        const auto enqueue =
            reinterpret_cast<CopSpawnServiceEnqueueFn>(
                table[game::slot::CopSpawnServiceEnqueue]);
        if (reinterpret_cast<std::uintptr_t>(reset) !=
                Rebase(game::address::function::CopSpawnServiceReset) ||
            reinterpret_cast<std::uintptr_t>(enqueue) !=
                Rebase(game::address::function::CopSpawnServiceEnqueue) ||
            !IsReadable(
                reinterpret_cast<const void*>(reset),
                sizeof(kExpectedCopSpawnServiceResetPrologue)) ||
            std::memcmp(
                reinterpret_cast<const void*>(reset),
                kExpectedCopSpawnServiceResetPrologue,
                sizeof(kExpectedCopSpawnServiceResetPrologue)) != 0 ||
            !IsReadable(
                reinterpret_cast<const void*>(enqueue),
                sizeof(kExpectedCopSpawnServiceEnqueuePrologue)) ||
            std::memcmp(
                reinterpret_cast<const void*>(enqueue),
                kExpectedCopSpawnServiceEnqueuePrologue,
                sizeof(kExpectedCopSpawnServiceEnqueuePrologue)) != 0) {
            return false;
        }

        const CIVehicle targetVehicle =
            CSimable(targetSimable).GetVehicle();
        const Vector3* targetPosition =
            targetVehicle.GetPosition();
        Vector3 heading{};
        if (!targetPosition ||
            !targetVehicle.GetHeading(heading)) {
            return false;
        }

        constexpr float kBehindDistances[] = {
            70.0f, 100.0f, 130.0f, 55.0f};
        constexpr float kLateralOffsets[] = {
            0.0f, 4.0f, -4.0f, 0.0f};
        const int variant = std::clamp(
            attempt, 0,
            static_cast<int>(
                sizeof(kBehindDistances) /
                sizeof(kBehindDistances[0])) - 1);
        const float behind = kBehindDistances[variant];
        const float lateral = kLateralOffsets[variant];
        Vector3 spawnPosition{
            targetPosition->x - heading.x * behind -
                heading.z * lateral,
            targetPosition->y,
            targetPosition->z - heading.z * behind +
                heading.x * lateral};

        // This is the exact pair of native calls made by ScriptSpawnCop, but
        // with a collision-free point on the target's current road direction
        // instead of asking the service to materialize a cop on the racer.
        reset(service, false);
        enqueue(
            service, &spawnPosition, &heading,
            m_config.m_szBackupFallbackVehicle,
            true, false);
        return true;
    }

    void SynchronizePoliceBackup(
        void* nativeManager,
        bool mayDispatchFallback = false) {
        const CAICopManager manager(nativeManager);
        if (!PoliceRuntimeHooksActive()) {
            ResetPoliceBackupObservation();
            ReleasePoliceBackupCapacityLease();
            return;
        }

        if (PoliceArrestRaceActive()) {
            EnsurePoliceBackupCapacity(manager);
        } else {
            ReleasePoliceBackupCapacityLease();
        }
        void* pursuit = m_pursuit.NativePursuit();
        if (!PursuitApi::IsSupported(pursuit)) {
            ResetPoliceBackupObservation();
            return;
        }

        if (m_world.m_pBackupPursuit != pursuit) {
            m_world.m_pBackupPursuit = pursuit;
            m_world.m_bInitialSupportGranted = false;
            m_world.m_bBackupSpawnObserved = false;
            ResetPendingBackupCountdown();
        }

        const int liveUnits = PursuitApi::CopCount(pursuit);
        const auto roster = manager.GetPoliceVehicleRoster();
        const int managedUnits = roster.IsValid()
            ? roster.GetCount()
            : -1;
        const int supportRequest =
            manager.GetSupportRequestCount();
        const bool requestPending =
            supportRequest > 0 &&
            manager.GetSupportRequestPursuit() == pursuit;
        const DWORD now = GetTickCount();

        if (requestPending &&
            m_world.m_pPendingBackupPursuit != pursuit) {
            BeginBackupCountdown(
                pursuit, liveUnits, now);
        }

        const bool trackedRequestCompleted =
            m_world.m_pPendingBackupPursuit == pursuit &&
            liveUnits >
                m_world.m_nBackupLiveUnitsAtRequest;
        if (trackedRequestCompleted &&
            requestPending &&
            m_world.m_nBackupFallbackAttempts > 0 &&
            manager.ClearSupportRequestIf(pursuit)) {
            DebugWrite(
                "scripted backup joined pursuit; cleared its superseded native request");
        }

        if (trackedRequestCompleted ||
            (!requestPending &&
             m_world.m_pPendingBackupPursuit == pursuit)) {
            ResetPendingBackupCountdown();
        } else if (
            requestPending &&
            mayDispatchFallback &&
            m_world.m_nBackupFallbackAttempts <
                kBackupFallbackMaximumAttempts &&
            static_cast<LONG>(
                now - m_world.m_dwBackupFallbackAttemptAt) >= 0 &&
            m_config.m_szBackupFallbackVehicle[0]) {
            void* target = PursuitApi::TargetSimable(
                PursuitApi::Target(pursuit));
            if (target &&
                target == m_pursuit.GetSession().activeTarget) {
                const int attempt =
                    m_world.m_nBackupFallbackAttempts;
                bool dispatched =
                    DispatchPoliceBackupAtSafeTransform(
                        target, attempt);
                if (!dispatched &&
                    attempt == 0 &&
                    m_hooks.m_pScriptSpawnCop) {
                    m_hooks.m_pScriptSpawnCop(
                        target,
                        m_config.m_szBackupFallbackVehicle,
                        true,
                        false);
                    dispatched = true;
                }
                ++m_world.m_nBackupFallbackAttempts;
                m_world.m_dwBackupFallbackAttemptAt =
                    now + kBackupFallbackRetryMs;
                char line[288]{};
                wsprintfA(
                    line,
                    "backup arrival fallback: pursuit=%p target=%p vehicle=%s attempt=%ld/%ld serviceDispatched=%ld",
                    pursuit, target,
                    m_config.m_szBackupFallbackVehicle,
                    attempt + 1,
                    kBackupFallbackMaximumAttempts,
                    dispatched ? 1L : 0L);
                DebugWrite(line);
            }
        }

        if (liveUnits > 1 || managedUnits > 0) {
            if (!m_world.m_bBackupSpawnObserved) {
                char line[176]{};
                wsprintfA(
                    line,
                    "native police backup observed: pursuit=%p live=%ld managed=%ld",
                    pursuit, liveUnits, managedUnits);
                DebugWrite(line);
                m_world.m_bBackupSpawnObserved = true;
            }
        }
    }

    int OnPursuitSupportRequest(void* pursuit) {
        const int nativeRequest =
            m_hooks.m_pPursuitSupportRequest
                ? m_hooks.m_pPursuitSupportRequest(pursuit)
                : 0;
        if (nativeRequest > 0) {
            if (pursuit == m_pursuit.NativePursuit() &&
                m_pursuit.GetSession().OwnsPursuit(pursuit)) {
                m_world.m_bInitialSupportGranted = true;
                BeginBackupCountdown(
                    pursuit,
                    PursuitApi::CopCount(pursuit),
                    GetTickCount());
            }
            return nativeRequest;
        }

        // AICopManager owns its +B8/+BC support queue. Returning the request
        // through the stock IPursuit contract lets the manager publish, retry
        // and clear it atomically. The former out-of-band field writes could
        // leave a destroyed AIPursuit pointer in +BC after a race transition.
        // One unit needs only one valid road spawn and cannot deadlock the
        // request behind the race route's four-candidate requirement. Once it
        // is attached, the stock support profile remains free to schedule the
        // normal larger waves.
        constexpr int kInitialNativeSupportRequest = 1;
        if (!PoliceRuntimeHooksActive() ||
            !PursuitApi::IsSupported(pursuit) ||
            pursuit != m_pursuit.NativePursuit() ||
            !m_pursuit.GetSession().OwnsPursuit(pursuit) ||
            m_world.m_bInitialSupportGranted ||
            PursuitApi::Status(pursuit) !=
                PursuitStatus::InitialChase ||
            PursuitApi::CopCount(pursuit) != 1) {
            return nativeRequest;
        }

        if (m_world.m_pBackupPursuit != pursuit) {
            m_world.m_pBackupPursuit = pursuit;
            m_world.m_bBackupSpawnObserved = false;
        }
        m_world.m_bInitialSupportGranted = true;
        BeginBackupCountdown(
            pursuit,
            PursuitApi::CopCount(pursuit),
            GetTickCount());
        char line[208]{};
        wsprintfA(
            line,
            "native IPursuit initial support granted: "
            "pursuit=%p request=%ld mode=%s",
            pursuit, kInitialNativeSupportRequest,
            PoliceArrestRaceActive() ? "race" : "freeroam");
        DebugWrite(line);
        return kInitialNativeSupportRequest;
    }

    void CancelOutgoingPolicePlayerPursuitRequest(
        void* manager) {
        void* pending = InterlockedExchangePointer(
            &m_pursuit.PendingVehicle(), nullptr);
        void* inFlight =
            m_pursuit.RequestInFlightVehicle();
        m_pursuit.RequestInFlightVehicle() = nullptr;

        const CAICopManager copManager(manager);
        if (!copManager.IsValid()) {
            return;
        }

        void* request =
            copManager.GetPursuitRequestVehicle();
        const bool requestBelongsToPlayer =
            request &&
            ((pending && request == pending) ||
             (inFlight && request == inFlight) ||
             (m_player.GetVehicle() &&
              request == m_player.GetVehicle()) ||
             (m_pursuit.RegisteredVehicle() &&
              request == m_pursuit.RegisteredVehicle()));
        if (requestBelongsToPlayer) {
            copManager.ClearPursuitRequestVehicleIf(
                request);
            DebugWrite(
                "cancelled outgoing PlayerCar pursuit request "
                "before world transition");
        }
    }

    void CompletePoliceWorldTransitionCleanup() {
        if (InterlockedCompareExchange(
                &m_world.m_bTransitionCleanupComplete,
                1L, 0L) != 0) {
            return;
        }

        const bool hadSoundRegistration =
            m_player.GetSoundRegistration().IsRegistered();
        const bool hadPursuitRegistration =
            m_pursuit.NativePursuit() ||
            m_pursuit.RegisteredVehicle();

        // This method is called only after the stock AICopManager::Update has
        // returned. Mutating SoundAI's attachment/voice-actor containers while
        // that update is walking them can invalidate its iterator and crash.
        SynchronizePlayerSoundAiRegistration(
            nullptr, nullptr, false);
        if (hadPursuitRegistration) {
            DetachPlayerFromPursuit();
        }

        m_pursuit.GetRadio().Clear();
        m_pursuit.GetBullhorn().Clear();
        if (hadSoundRegistration ||
            hadPursuitRegistration) {
            DebugWrite(
                "police-player native activities detached "
                "after AICopManager world-transition update");
        }
    }

    void ApplyPlayerBarrierFilter() {
        if (!m_config.m_bIgnoreTrackBarriers) {
            RestorePlayerBarrierFilter();
            return;
        }
        const auto race = CRaceStatus::Get();
        if (!m_world.m_bBarrierFilterSupported ||
            !race.IsRaceTimerRunning() || !race.GetParameters()) {
            return;
        }
        m_barrierFilter.Apply(CSimable(PlayerSimable()));
    }

    void RestorePlayerBarrierFilter() {
        m_barrierFilter.Restore(CSimable(PlayerSimable()));
    }

    bool PolicePlayerMode(void** playerVehicleOut, void** playerSimableOut) {
        int gate = 0;
        if (!m_config.m_bEnabled) gate = 1;
        if (!gate && !m_lifecycle.IsCoreReady()) gate = 2;

        void* playerSimable = gate ? nullptr : PlayerSimable();
        if (!gate && !playerSimable) gate = 4;
        const CSimable simable(playerSimable);
        const CIVehicle vehicle = simable.GetVehicle();
        void* playerVehicle = vehicle.GetNativeObject();
        if (!gate && !vehicle.IsValid()) gate = 5;
        if (!gate && !vehicle.IsPoliceVehicle()) {
            gate = 6;
        }

        if (gate != m_world.m_nLastModeGate && m_config.m_bDebugLog) {
            switch (gate) {
                case 0:
                    DebugWrite(
                        RaceIsActive()
                            ? "mode check: active COP player found in race"
                            : "mode check: active COP player found in FREEROAM");
                    break;
                case 1: DebugWrite("mode check: plugin disabled"); break;
                case 2: DebugWrite("mode check: core police hooks unavailable"); break;
                case 4: DebugWrite("mode check: player simable unavailable"); break;
                case 5: DebugWrite("mode check: player IVehicle unavailable"); break;
                case 6: DebugWrite("mode check: player vehicle name is not COP*"); break;
            }
            m_world.m_nLastModeGate = gate;
        }
        if (gate) return false;
        if (playerVehicleOut) *playerVehicleOut = playerVehicle;
        if (playerSimableOut) *playerSimableOut = playerSimable;
        return true;
    }

    SPolicePlayerFrameContext CapturePolicePlayerFrame() {
        SPolicePlayerFrameContext frame{};
        frame.m_bPoliceVehicle =
            PolicePlayerMode(
                &frame.m_pVehicle,
                &frame.m_pSimable);
        const CRaceStatus raceStatus =
            CRaceStatus::Get();
        frame.m_bLoading =
            raceStatus.IsLoading();
        frame.m_bFreeroam =
            raceStatus.IsFreeroam();
        frame.m_bRaceActive =
            raceStatus.IsRacing();
        bool raceGameplayReady = true;
        if (frame.m_bRaceActive) {
            void* const event =
                raceStatus.GetParameters();
            if (m_world.m_pRaceStartEvent != event) {
                m_world.m_pRaceStartEvent = event;
                m_world.m_bRaceGameplayReady = false;
                m_world.m_bRaceStartDeferredLogged = false;
            }
            if (!m_world.m_bRaceGameplayReady &&
                raceStatus.IsRaceTimerRunning()) {
                m_world.m_bRaceGameplayReady = true;
                char line[224]{};
                wsprintfA(
                    line,
                    "native race timer started; police runtime enabled after pre-race NIS: mode=%ld pursuitRaces=%ld require=%ld",
                    raceStatus.GetRaceType(),
                    m_config.m_bReworkPursuitRacesEnabled ? 1L : 0L,
                    m_config.m_bRequirePursuitRaces ? 1L : 0L);
                DebugWrite(line);
            }
            raceGameplayReady =
                m_world.m_bRaceGameplayReady;
            if (!raceGameplayReady &&
                !m_world.m_bRaceStartDeferredLogged) {
                DebugWrite(
                    "police runtime deferred until pre-race NIS and countdown complete");
                m_world.m_bRaceStartDeferredLogged = true;
            }
        } else {
            m_world.m_pRaceStartEvent = nullptr;
            m_world.m_bRaceGameplayReady = false;
            m_world.m_bRaceStartDeferredLogged = false;
        }
        frame.m_bDrivingSessionActive =
            frame.m_bPoliceVehicle &&
            raceStatus.IsDrivingSessionActive() &&
            raceGameplayReady;
        return frame;
    }

    bool PoliceRaceFeaturesEnabled() {
        return RaceIsActive() &&
            (!m_config.m_bRequirePursuitRaces || m_config.m_bReworkPursuitRacesEnabled);
    }

    bool IsRaceOpponent(
        void* racerSimable, void* playerSimable) {
        if (!racerSimable ||
            racerSimable == playerSimable) {
            return false;
        }
        return CRaceStatus::Get().
            ContainsRacer(racerSimable);
    }

    bool IsResolvedRaceOpponent(void* racerSimable) {
        void* const event = RaceParameters();
        return m_race.IsArrestedOpponent(
                   event, racerSimable) ||
            m_race.IsFinishedOpponent(
                   event, racerSimable);
    }

    PoliceRaceRoster ReadPoliceRaceRoster(
        void* playerSimable) {
        PoliceRaceRoster roster{};
        const CRaceStatus race =
            CRaceStatus::Get();
        for (int index = 0;
             index < race.GetRacerCount();
             ++index) {
            const auto info = race.GetRacer(index);
            void* simable = info.GetSimable();
            if (!simable || simable == playerSimable) {
                continue;
            }
            ++roster.opponents;
            if (m_race.IsFinishedOpponent(race.GetParameters(), simable)) {
                ++roster.escaped;
                continue;
            }
            if (info.IsBusted() ||
                m_race.IsArrestedOpponent(
                    race.GetParameters(), simable)) {
                ++roster.arrested;
                continue;
            }
            if (info.IsFinished()) {
                ++roster.escaped;
            } else if (info.IsDisabled() || info.DidNotFinish()) {
                ++roster.disabledWithoutArrest;
            }
        }
        // Native teardown may remove the Simable from the live game-element
        // table before the final HUD tick. Event records remain authoritative.
        for (int i = 0; i < m_race.GetArrestedOpponentCount(); ++i) {
            void* racer = m_race.GetArrestedOpponent(i);
            if (m_race.IsArrestedOpponent(race.GetParameters(), racer) &&
                !race.ContainsRacer(racer)) {
                ++roster.opponents;
                ++roster.arrested;
            }
        }
        for (int i = 0; i < m_race.GetFinishedOpponentCount(); ++i) {
            void* racer = m_race.GetFinishedOpponent(i);
            if (m_race.IsFinishedOpponent(race.GetParameters(), racer) &&
                !race.ContainsRacer(racer)) {
                ++roster.opponents;
                ++roster.escaped;
            }
        }
        return roster;
    }

    bool RacerInfoAllowsTarget(void* simable) {
        const CRaceStatus race =
            CRaceStatus::Get();
        if (m_race.IsArrestedOpponent(
                race.GetParameters(), simable) ||
            m_race.IsFinishedOpponent(
                race.GetParameters(), simable)) {
            return false;
        }
        const auto racer = race.FindRacer(simable);
        return racer.IsAvailablePursuitTarget();
    }

    bool IsUsableRacer(void* wantedSimable) {
        if (!wantedSimable || !RacerInfoAllowsTarget(wantedSimable)) return false;
        const CIVehicle vehicle =
            CSimable(wantedSimable).GetVehicle();
        return vehicle.IsValid() &&
            vehicle.IsActive() &&
            !vehicle.IsDestroyed();
    }

    float DistanceSquared(const Vector3& a, const Vector3& b) {
        const float dx = a.x - b.x;
        const float dy = a.y - b.y;
        const float dz = a.z - b.z;
        return dx * dx + dy * dy + dz * dz;
    }

    bool IsRacerDetected(
        void* playerVehicle, const PursuitTargetContext& target) {
        const CIVehicle player(playerVehicle);
        const CIVehicle racer(target.vehicle);
        const Vector3* playerPosition = player.GetPosition();
        const Vector3* targetPosition = racer.GetPosition();
        if (!playerPosition || !targetPosition) {
            return false;
        }

        // Target contexts are refreshed on the retarget interval, but pursuit
        // perception is sampled every frame.  Never reject a newly selected
        // visible target using the previous refresh's cached distance.
        const float distanceSquared =
            DistanceSquared(*playerPosition, *targetPosition);
        const float maximumDistanceSquared =
            m_config.m_fDetectionRange * m_config.m_fDetectionRange;
        if (distanceSquared > maximumDistanceSquared) {
            return false;
        }
        if (distanceSquared <=
            kCloseRangeDetectionMeters * kCloseRangeDetectionMeters) {
            return true;
        }

        Vector3 heading{};
        if (!player.GetHeading(heading)) {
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
        return directionDot >= m_config.m_fDetectionFOVCosine;
    }

    void UpdatePlayerPursuitObservation(
        void* playerVehicle, DWORD now) {
        auto& pursuitAi = m_player.GetPursuitAI();
        void* observedTarget =
            m_pursuit.GetSession().IsActive()
                ? m_pursuit.GetSession().activeTarget
                : m_pursuit.FocusTarget();
        auto* target = FindPursuitTarget(observedTarget);
        PursuitTargetContext directTarget{};
        if (!target && observedTarget) {
            directTarget.simable = observedTarget;
            directTarget.vehicle =
                CSimable(observedTarget).
                    GetVehicle().GetNativeObject();
            target = directTarget.vehicle
                ? &directTarget
                : nullptr;
        }
        pursuitAi.canSeeTarget =
            pursuitAi.inPursuit &&
            target &&
            IsRacerDetected(playerVehicle, *target);
        if (pursuitAi.canSeeTarget) {
            pursuitAi.targetSeenAt = now;
        }
        SynchronizePlayerPursuitSight();
    }

    void* CopManager() {
        return CAICopManager::Get().
            GetNativeObject();
    }

    bool ReadCopManagerPoliceRoster(
        void* manager, void*** data, int* capacity, int* count) {
        const auto roster =
            CAICopManager(manager).
                GetPoliceVehicleRoster();
        if (!roster.IsValid()) {
            return false;
        }
        if (data) *data = roster.GetData();
        if (capacity) *capacity = roster.GetCapacity();
        if (count) *count = roster.GetCount();
        return true;
    }

    bool IsVehicleInCopManagerPoliceRoster(
        void* manager, void* vehicle, int* rosterCount = nullptr) {
        const auto roster =
            CAICopManager(manager).
                GetPoliceVehicleRoster();
        if (!IsReadable(vehicle) || !roster.IsValid()) {
            if (rosterCount) *rosterCount = -1;
            return false;
        }
        if (rosterCount) {
            *rosterCount = roster.GetCount();
        }
        return roster.Contains(vehicle);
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
            if (update.activityAlreadyAttached) {
                DebugWrite(
                    "SoundAI voice actor reused PlayerCar native "
                    "IAttachable graph edge");
            }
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
                ? m_player.GetSoundRegistration().ResolveActivity(
                      manager)
                : nullptr;
        const bool sameRejectedIdentity =
            shouldRegister &&
            !m_player.GetSoundRegistration().IsRegistered() &&
            desiredActivity &&
            desiredActivity == m_player.GetDiagnostics().m_pRejectedSoundActivity &&
            playerVehicle == m_player.GetDiagnostics().m_pRejectedSoundVehicle &&
            playerSimable == m_player.GetDiagnostics().m_pRejectedSoundSimable;
        if (sameRejectedIdentity) {
            return;
        }
        if (shouldRegister &&
            !m_player.GetSoundRegistration().IsRegistered() &&
            static_cast<LONG>(
                m_player.GetDiagnostics().m_dwNextSoundRegistrationAttempt - now) > 0) {
            return;
        }

        int rosterBefore = -1;
        ReadCopManagerPoliceRoster(
            manager, nullptr, nullptr, &rosterBefore);
        const auto update =
            m_player.GetSoundRegistration().Synchronize(
                manager, playerVehicle, playerSimable,
                shouldRegister);
        int rosterAfter = -1;
        ReadCopManagerPoliceRoster(
            manager, nullptr, nullptr, &rosterAfter);
        LogPlayerSoundAiRegistration(
            update, rosterBefore, rosterAfter);

        if (update.attachSucceeded) {
            m_player.GetDiagnostics().m_dwNextSoundRegistrationAttempt = 0;
            m_player.GetDiagnostics().m_pRejectedSoundActivity = nullptr;
            m_player.GetDiagnostics().m_pRejectedSoundVehicle = nullptr;
            m_player.GetDiagnostics().m_pRejectedSoundSimable = nullptr;
            m_player.GetDiagnostics().m_bSoundRegistrationFailed = false;
            DebugWrite(
                "PlayerCar registered as a native EAXCop radio actor "
                "outside AICopManager AI roster");
            return;
        }
        if (!shouldRegister) {
            m_player.GetDiagnostics().m_dwNextSoundRegistrationAttempt = 0;
            m_player.GetDiagnostics().m_pRejectedSoundActivity = nullptr;
            m_player.GetDiagnostics().m_pRejectedSoundVehicle = nullptr;
            m_player.GetDiagnostics().m_pRejectedSoundSimable = nullptr;
            m_player.GetDiagnostics().m_bSoundRegistrationFailed = false;
            return;
        }
        if (update.activityUnavailable) {
            m_player.GetDiagnostics().m_dwNextSoundRegistrationAttempt = now + 1000u;
            if (!m_player.GetDiagnostics().m_bSoundRegistrationFailed) {
                DebugWrite(
                    "SoundAI activity unavailable or vtable mismatch; "
                    "player voice-unit registration will retry");
                m_player.GetDiagnostics().m_bSoundRegistrationFailed = true;
            }
        } else if (
            update.attachAttempted &&
            !update.attachSucceeded) {
            m_player.GetDiagnostics().m_dwNextSoundRegistrationAttempt = 0;
            m_player.GetDiagnostics().m_pRejectedSoundActivity = update.activity;
            m_player.GetDiagnostics().m_pRejectedSoundVehicle = playerVehicle;
            m_player.GetDiagnostics().m_pRejectedSoundSimable = playerSimable;
            if (!m_player.GetDiagnostics().m_bSoundRegistrationFailed) {
                DebugWrite(
                    update.activityAttachSucceeded
                        ? "SoundAI failed to create PlayerCar EAXCop actor; "
                          "retry suppressed until the activity or PlayerCar "
                          "identity changes"
                        : "SoundAI rejected PlayerCar Attach; retry suppressed "
                    "until the activity or PlayerCar identity changes");
                m_player.GetDiagnostics().m_bSoundRegistrationFailed = true;
            }
        }
    }

    bool PlayerHasPursuitSight(void* pursuit) {
        if (!PursuitApi::IsSupported(pursuit)) {
            return false;
        }
        const CAIPursuit nativePursuit(pursuit);
        // The stock pursuit board already consumes these two native fields.
        // Use the same observation for radio and music, while retaining the
        // close-range/FOV bridge as an early positive signal between native
        // pursuit updates.
        return m_player.GetPursuitAI().canSeeTarget ||
            nativePursuit.IsPerpInSight();
    }

    void SynchronizePoliceRadioContext() {
        void* soundActivity =
            m_player.GetSoundRegistration().Activity();
        void* voiceActor =
            m_player.GetSoundRegistration().VoiceActor();
        void* pursuit =
            PursuitApi::IsSupported(
                m_pursuit.NativePursuit())
                ? m_pursuit.NativePursuit()
                : nullptr;
        const bool active =
            PlayerPursuitPresentationActive();
        const bool playerHasSight =
            active &&
            PlayerHasPursuitSight(pursuit);
        const bool cooldown =
            active && pursuit &&
            PursuitApi::InCooldown(pursuit) &&
            !playerHasSight;
        const bool offenderBusted =
            pursuit &&
            (PursuitApi::IsPerpBusted(pursuit) ||
             PursuitApi::Status(pursuit) ==
                 PursuitStatus::Busted);
        SynchronizePlayerSpeechContext(m_soundAi.ResolvePrimary(soundActivity));
        const auto update = m_pursuit.GetRadio().Synchronize(
            soundActivity,
            voiceActor,
            pursuit, active, cooldown,
            offenderBusted,
            GetTickCount());

        // SoundAI::UpdateStateMachines calls SyncPursuit only when one of its
        // existing pursuit pointers fails a native predicate. With multiple
        // AI racers, both pointers can remain valid while naming a different
        // pursuit, so the conditional callsite hook never gets another chance
        // to promote PlayerCar's selected target. Maintain the two native
        // slots here every gameplay frame, immediately before MusicFlow reads
        // them below.
        void* soundAi =
            m_soundAi.ResolvePrimary(soundActivity);
        const auto promotion =
            m_pursuit.GetRadio().PromoteAfterNativeSync(
                soundAi);
        if (promotion.promoted) {
            m_pursuit.GetDiagnostics().m_pRadioPromotionFailure =
                nullptr;
            if (m_pursuit.GetDiagnostics().m_pRadioPromotedPursuit !=
                promotion.selectedPursuit) {
                char line[288]{};
                wsprintfA(
                    line,
                    "PlayerCar visual pursuit bound to SoundAI: "
                    "sound=%p pursuit=%p previous=%p nativeAI=%p "
                    "reboundAI=%ld normalized=%ld",
                    promotion.soundAi,
                    promotion.selectedPursuit,
                    promotion.previousPursuit,
                    promotion.nativeAiPursuit,
                    promotion.reboundNativeAiPursuit ? 1 : 0,
                    promotion.normalizedConversationState ? 1 : 0);
                DebugWrite(line);
                m_pursuit.GetDiagnostics().m_pRadioPromotedPursuit =
                    promotion.selectedPursuit;
            }
        }

        if ((update.targetReacquired ||
             update.targetSwitchReacquired) &&
            promotion.promoted) {
            const auto visual =
                m_soundAi.DispatchRegainVisual(
                    soundActivity,
                    voiceActor,
                    pursuit);
            char line[512]{};
            wsprintfA(
                line,
                "PlayerCar native RegainVisual: pursuit=%p actor=%p "
                "invoked=%ld context=%ld focus=%ld actors=%ld "
                "reason=%s",
                pursuit,
                visual.actor,
                visual.invoked ? 1 : 0,
                visual.pursuitContextMatched ? 1 : 0,
                visual.focus,
                visual.voiceActorCount,
                update.targetSwitchReacquired
                    ? "target-switch"
                    : "cooldown-recovery");
            DebugWrite(line);
        }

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
                "native PlayerCar arrest radio event requested: "
                "pursuit=%p previousState=%ld previousFocus=%ld "
                "actors=%ld",
                pursuit,
                update.bustedOutcome.previousState,
                update.bustedOutcome.previousFocus,
                update.bustedOutcome.voiceActorCount);
            DebugWrite(line);
        }
        if (update.roadblock.invoked) {
            char line[224]{};
            wsprintfA(
                line,
                "native RoadblockFlow radio update invoked: "
                "pursuit=%p flow=%p flags=%08lX->%08lX",
                pursuit,
                update.roadblock.flow,
                update.roadblock.flagsBefore,
                update.roadblock.flagsAfter);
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
                "setup=%p stage=%ld->%ld dispatch=%p",
                pursuit,
                update.startReport.actor,
                update.startReport.actorStateBefore,
                update.startReport.actorStateAfter,
                update.startReport.pursuitState,
                update.startReport.focus,
                update.startReport.voiceActorCount,
                update.startReport.leaderAccepted ? 1 : 0,
                update.startReport.setupFlow,
                update.startReport.setupStageBefore,
                update.startReport.setupStageAfter,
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
                "setup=%p stage=%ld->%ld dispatch=%p/%ld",
                pursuit,
                update.startReport.actor,
                update.startReport.actorStateBefore,
                update.startReport.actorStateAfter,
                update.startReport.pursuitState,
                update.startReport.voiceActorCount,
                update.startReport.leaderAttempted ? 1 : 0,
                update.startReport.leaderAccepted ? 1 : 0,
                update.startReport.setupFlow,
                update.startReport.setupStageBefore,
                update.startReport.setupStageAfter,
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
        if (update.targetSwitchCompleted) {
            char line[192]{};
            wsprintfA(
                line,
                "police radio context retargeted without "
                "ending operation: pursuit=%p",
                pursuit);
            DebugWrite(line);
        }
        if (update.targetSwitchExpired) {
            DebugWrite(
                "police radio target-switch hand-off expired");
        }

        if (!m_pursuit.GetRadio().IsActive()) {
            m_pursuit.GetDiagnostics().m_pRadioPromotedPursuit = nullptr;
            m_pursuit.GetDiagnostics().m_pRadioPromotionFailure = nullptr;
        }
    }

    void StopPolicePursuitMusic(bool preserveContinuation = false) {
        if (preserveContinuation &&
            m_pursuitContinuation.IsPending()) {
            // The race-scoped pursuit is being replaced, not completed.
            // Keep the score lease until Free Roam confirms or cancels it.
            return;
        }
        const auto update =
            m_pursuit.GetMusic().Stop();
        const auto nativeUpdate =
            m_interactiveMusic.Synchronize(
                m_player.GetSoundRegistration().Activity(),
                update);
        if (update.m_bRelease) {
            char line[288]{};
            wsprintfA(
                line,
                "native police pursuit music released: "
                "pursuit=%p sound=%p state=%ld->%ld native=%ld "
                "music=%p mode=%ld->%ld stopped=%ld",
                update.m_pPursuit,
                nativeUpdate.m_pSoundAi,
                nativeUpdate.m_nPreviousState,
                nativeUpdate.m_nState,
                nativeUpdate.m_bReleased ? 1 : 0,
                nativeUpdate.m_pMusicFlow,
                nativeUpdate.m_nPreviousMusicMode,
                nativeUpdate.m_nMusicMode,
                nativeUpdate.m_bMusicStopped ? 1 : 0);
            DebugWrite(line);
        }
    }

    void SynchronizePolicePursuitMusic(
        void* playerVehicle,
        bool policeArrestRace) {
        if (m_pursuitContinuation.IsPending()) {
            // Do not publish the outgoing world's pursuit pointers or release
            // its music while the continuation resolves and rejoins the target.
            return;
        }
        const bool pursuitActive =
            PlayerPursuitPresentationActive();
        void* pursuit =
            pursuitActive &&
            PursuitApi::IsSupported(
                m_pursuit.GetSession().activePursuit)
                ? m_pursuit.GetSession().activePursuit
                : nullptr;
        void* target =
            pursuit
                ? m_pursuit.GetSession().activeTarget
                : nullptr;

        cpa::SPolicePursuitMusicContext context{};
        context.m_pOperation =
            policeArrestRace
                ? RaceParameters()
                : playerVehicle;
        context.m_pPursuit = pursuit;
        context.m_pTarget = target;
        context.m_bRuntimeActive =
            PoliceRuntimeHooksActive();
        context.m_bPursuitConfirmed =
            pursuitActive;
        context.m_bJoinPending =
            m_pursuit.GetSession().IsJoining();
        context.m_bKeepBetweenTargets =
            policeArrestRace ||
            m_pursuit.GetTargetSelector().
                IsInProgress();
        context.m_bRaceOperation =
            policeArrestRace;
        // Ordinary races still classify PlayerCar as a racer. Their exit can
        // replace the score even when the police-only race rules are disabled.
        context.m_bRaceWorld = !CRaceStatus::Get().IsFreeroam();
        if (pursuit && target)
        {
            const CAIPursuit nativePursuit(pursuit);
            PursuitTargetContext* targetContext =
                FindPursuitTarget(target);
            // Consume the same per-frame observation exposed by the player's
            // IPursuitAI bridge.  Recomputing against the periodically cached
            // target context here made radio, music and pursuit AI disagree.
            const bool playerHasSight =
                PlayerHasPursuitSight(pursuit);
            const CIVehicle policeVehicle(playerVehicle);
            const CIVehicle targetVehicle(
                targetContext
                    ? targetContext->vehicle
                    : CSimable(target).
                        GetVehicle().GetNativeObject());
            const Vector3* policePosition =
                policeVehicle.GetPosition();
            const Vector3* targetPosition =
                targetVehicle.GetPosition();
            context.m_fDistanceToTargetSquared =
                policePosition && targetPosition
                    ? DistanceSquared(
                          *policePosition,
                          *targetPosition)
                    : targetContext
                        ? targetContext->
                            distanceToPlayerSquared
                        : 0.0f;
            context.m_fArrestProgress =
                nativePursuit.GetArrestProgress();
            context.m_fPoliceSpeed =
                policeVehicle.GetAbsoluteSpeed();
            context.m_fTargetSpeed =
                targetVehicle.GetAbsoluteSpeed();
            context.m_bTargetInSight = playerHasSight;
            context.m_bPursuitInCooldown =
                nativePursuit.IsInCooldown() &&
                !playerHasSight;
            context.m_bTargetBusted =
                nativePursuit.IsPerpBusted();
        }

        const auto update =
            m_pursuit.GetMusic().Synchronize(
                context);
        const auto nativeUpdate =
            m_interactiveMusic.Synchronize(
                m_player.GetSoundRegistration().Activity(),
                update);

        if (((update.m_bAcquire ||
              update.m_bRebind ||
              update.m_bReacquired) &&
             nativeUpdate.m_bPublished) ||
            (nativeUpdate.m_bMusicStartAttempted &&
             nativeUpdate.m_bMusicStarted) ||
            nativeUpdate.m_bRaceMusicRestored) {
            char line[576]{};
            wsprintfA(
                line,
                "native police pursuit music %s: "
                "pursuit=%p target=%p sound=%p state=%ld->%ld "
                "focus=%ld->%ld restored=%ld "
                "music=%p mode=%ld->%ld start=%ld/%ld "
                "slot=%ld audible=%ld raceFallback=%ld "
                "raceRestored=%ld event=%08lX/%08lX gate=%ld/%ld "
                "control=%ld/%ld native=%ld->%ld override=%ld",
                update.m_bAcquire
                    ? "acquired"
                    : update.m_bRebind
                        ? "retargeted"
                        : "reacquired",
                update.m_pPursuit,
                update.m_pTarget,
                nativeUpdate.m_pSoundAi,
                nativeUpdate.m_nPreviousState,
                nativeUpdate.m_nState,
                nativeUpdate.m_nPreviousFocus,
                nativeUpdate.m_nFocus,
                nativeUpdate.m_bPursuitContextRestored ? 1 : 0,
                nativeUpdate.m_pMusicFlow,
                nativeUpdate.m_nPreviousMusicMode,
                nativeUpdate.m_nMusicMode,
                nativeUpdate.m_bMusicStartAttempted ? 1 : 0,
                nativeUpdate.m_bMusicStarted ? 1 : 0,
                nativeUpdate.m_nMusicSlotState,
                nativeUpdate.m_bMusicAudible ? 1 : 0,
                nativeUpdate.m_bRaceMusicFallback ? 1 : 0,
                nativeUpdate.m_bRaceMusicRestored ? 1 : 0,
                nativeUpdate.m_nCurrentMusicEvent,
                nativeUpdate.m_nRestoredRaceEvent,
                nativeUpdate.m_bAudioGateAcquired ? 1 : 0,
                nativeUpdate.m_bAudioGateHeld ? 1 : 0,
                nativeUpdate.m_nControl,
                nativeUpdate.m_bControlPublished ? 1 : 0,
                nativeUpdate.m_nPreviousControl,
                nativeUpdate.m_nAppliedControl,
                nativeUpdate.m_bControlWasOverridden ? 1 : 0);
            DebugWrite(line);
        }
    }

    void SynchronizePoliceBullhorn(
        void* playerVehicle, DWORD now) {
        void* pursuit =
            PursuitApi::IsSupported(
                m_pursuit.GetSession().activePursuit)
                ? m_pursuit.GetSession().activePursuit
                : nullptr;
        const bool pursuitActive =
            m_config.m_bBullhornEnabled &&
            PlayerPursuitPresentationActive() &&
            pursuit &&
            !PursuitApi::InCooldown(pursuit);

        void* targetVehicle = nullptr;
        float distanceSquared = 0.0f;
        bool commandEligible = false;
        auto* activeTarget = pursuitActive
            ? FindPursuitTarget(
                  m_pursuit.GetSession().activeTarget)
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
                    m_config.m_fBullhornRange *
                        m_config.m_fBullhornRange;
            }
        }

        const auto update = m_pursuit.GetBullhorn().Synchronize(
            m_player.GetSoundRegistration().Activity(),
            m_player.GetSoundRegistration().VoiceActor(),
            pursuit, pursuitActive,
            commandEligible, now);
        if (update.pursuitChanged) {
            m_pursuit.GetDiagnostics().m_pBullhornFailure = nullptr;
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
            char line[288]{};
            wsprintfA(
                line,
                "native PlayerCar bullhorn command requested: "
                "pursuit=%p actor=%p target=%p distance=%ldm "
                "targetSpeed=%ldkph actorState=%ld actors=%ld "
                "bullhorn=%ld",
                pursuit,
                update.speech.actor,
                m_pursuit.GetSession().activeTarget,
                distanceMeters,
                targetSpeedKph,
                update.speech.actorState,
                update.speech.voiceActorCount,
                update.speech.setupInvoked ? 1 : 0);
            DebugWrite(line);
            m_pursuit.GetDiagnostics().m_pBullhornFailure = nullptr;
        } else if (
            update.retryScheduled &&
            m_pursuit.GetDiagnostics().m_pBullhornFailure != pursuit) {
            char line[320]{};
            wsprintfA(
                line,
                "PlayerCar bullhorn voice unavailable; retry scheduled: "
                "pursuit=%p actor=%p attempted=%ld actors=%ld "
                "context=%ld leader=%ld/%ld",
                pursuit,
                update.speech.actor,
                update.speech.attempted ? 1 : 0,
                update.speech.voiceActorCount,
                update.speech.pursuitContextMatched ? 1 : 0,
                update.speech.leaderAttempted ? 1 : 0,
                update.speech.leaderAccepted ? 1 : 0);
            DebugWrite(line);
            m_pursuit.GetDiagnostics().m_pBullhornFailure = pursuit;
        }
        if (!pursuitActive) {
            m_pursuit.GetDiagnostics().m_pBullhornFailure = nullptr;
        }
    }

    void SynchronizeSuspectObservations(DWORD now) {
        void* pursuit =
            PursuitApi::IsSupported(
                m_pursuit.GetSession().activePursuit)
                ? m_pursuit.GetSession().activePursuit
                : nullptr;
        const bool pursuitActive =
            PlayerPursuitPresentationActive() &&
            pursuit &&
            !PursuitApi::InCooldown(pursuit);
        auto* target = pursuitActive
            ? FindPursuitTarget(
                  m_pursuit.GetSession().activeTarget)
            : nullptr;

        const auto update =
            m_pursuit.GetSuspectObservations().
                Synchronize(
                    m_player.GetSoundRegistration().
                        Activity(),
                    m_player.GetSoundRegistration().
                        VoiceActor(),
                    pursuit,
                    target ? target->vehicle : nullptr,
                    pursuitActive,
                    now);
        if (!update.m_bManeuverDetected) {
            return;
        }

        const char* maneuver = "BEHAVIOUR";
        switch (update.m_maneuver) {
        case cpa::nfs::EPoliceSuspectManeuver::Brake:
            maneuver = "BRAKE";
            break;
        case cpa::nfs::EPoliceSuspectManeuver::UTurn:
            maneuver = "U-TURN";
            break;
        case cpa::nfs::EPoliceSuspectManeuver::Behaviour:
            break;
        }

        char line[320]{};
        wsprintfA(
            line,
            "suspect maneuver %s: pursuit=%p target=%p "
            "speed=%ldkph decel=%ld/10mps2 headingDot=%ld/1000 "
            "voice=%ld context=%ld focus=%ld actors=%ld",
            maneuver,
            pursuit,
            target ? target->simable : nullptr,
            static_cast<int>(
                update.m_fSpeedMetersPerSecond *
                    kKilometersPerHourPerMeterPerSecond +
                0.5f),
            static_cast<int>(
                update.m_fDeceleration * 10.0f),
            static_cast<int>(
                update.m_fHeadingDot * 1000.0f),
            update.m_speech.invoked ? 1 : 0,
            update.m_speech.pursuitContextMatched ? 1 : 0,
            update.m_speech.focus,
            update.m_speech.voiceActorCount);
        DebugWrite(line);
    }

    void OnSoundAiSyncPursuit(void* soundAi) {
        if (!m_hooks.m_pSoundAiSyncPursuit) return;
        if (!PoliceRuntimeHooksActive()) {
            // GRaceStatus enters loading before PlayerCar and mPlayMode are
            // replaced. Do not restore the promoted pursuit after native
            // SoundAI has begun detaching the outgoing world.
            m_pursuit.GetRadio().Clear();
            m_pursuit.GetDiagnostics().m_pRadioPromotedPursuit = nullptr;
            m_pursuit.GetDiagnostics().m_pRadioPromotionFailure = nullptr;
            m_hooks.m_pSoundAiSyncPursuit(soundAi);
            return;
        }
        m_hooks.m_pSoundAiSyncPursuit(soundAi);

        const auto promotion =
            m_pursuit.GetRadio().PromoteAfterNativeSync(soundAi);
        if (promotion.promoted) {
            m_pursuit.GetDiagnostics().m_pRadioPromotionFailure = nullptr;
            if (m_pursuit.GetDiagnostics().m_pRadioPromotedPursuit !=
                promotion.selectedPursuit) {
                char line[320]{};
                wsprintfA(
                    line,
                    "native police radio pursuit activated: "
                    "sound=%p pursuit=%p nativeAI=%p previous=%p "
                    "state=%ld focus=%ld actors=%ld "
                    "attached=%ld/%ld reboundAI=%ld normalized=%ld",
                    promotion.soundAi,
                    promotion.selectedPursuit,
                    promotion.nativeAiPursuit,
                    promotion.previousPursuit,
                    promotion.previousState,
                    promotion.focus,
                    promotion.voiceActorCount,
                    promotion.selectedPursuitAlreadyAttached ? 1 : 0,
                    promotion.attachedSelectedPursuit ? 1 : 0,
                    promotion.reboundNativeAiPursuit ? 1 : 0,
                    promotion.normalizedConversationState ? 1 : 0);
                DebugWrite(line);
                m_pursuit.GetDiagnostics().m_pRadioPromotedPursuit =
                    promotion.selectedPursuit;
            }
            return;
        }

        if (promotion.attempted &&
            m_pursuit.GetDiagnostics().m_pRadioPromotionFailure !=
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
            m_pursuit.GetDiagnostics().m_pRadioPromotionFailure =
                promotion.selectedPursuit;
        }
    }

    void SynchronizePlayerSpeechContext(void* soundAi) {
        if (!PoliceRuntimeHooksActive() || !m_pursuit.GetRadio().IsActive() ||
            !soundAi || m_soundAi.ResolvePrimary(
                m_player.GetSoundRegistration().Activity()) != soundAi) return;
        void* pursuit = m_pursuit.GetRadio().Pursuit();
        m_soundAi.SynchronizePlayerContext(
            m_player.GetSoundRegistration().Activity(),
            m_player.GetSoundRegistration().VoiceActor(), pursuit,
            m_player.GetVehicle(), PlayerHasPursuitSight(pursuit));
    }

    void OnSoundAiUpdateVoiceActors(void* soundAi) {
        if (!m_hooks.m_pSoundAiUpdateVoiceActors) return;
        m_hooks.m_pSoundAiUpdateVoiceActors(soundAi);
        // LocalPlayer telemetry and the AI-only actor pass have now finished.
        // Publish the selected offender before the native speech scheduler.
        if (m_soundAi.ResolvePrimary(
                m_player.GetSoundRegistration().Activity()) == soundAi) {
            SynchronizePlayerSpeechContext(soundAi);
        }
    }

    void OnSoundAiUpdatePoliceVehicles(void* soundAi) {
        if (!m_hooks.m_pSoundAiUpdatePoliceVehicles) return;

        // Preserve the complete native observation pass first. PlayerCar is
        // then folded into the same minimum-distance value as an additional
        // police unit; every other AI-cop contribution remains untouched.
        m_hooks.m_pSoundAiUpdatePoliceVehicles(soundAi);
        if (!PoliceRuntimeHooksActive() ||
            !PlayerPursuitPresentationActive() ||
            !IsReadable(
                soundAi,
                game::layout::SoundAiCopObservationCount +
                    sizeof(std::uint16_t))) {
            return;
        }

        void* pursuit = m_pursuit.GetSession().activePursuit;
        const void* soundPursuit = game::Field<void*>(
            soundAi, game::layout::SoundAiPursuit);
        const void* soundAiPursuit = game::Field<void*>(
            soundAi, game::layout::SoundAiAiPursuit);
        if ((pursuit != soundPursuit &&
             pursuit != soundAiPursuit) ||
            !PursuitApi::IsSupported(pursuit)) {
            return;
        }

        const CIVehicle playerVehicle(m_player.GetVehicle());
        const CIVehicle targetVehicle =
            CSimable(CAIPursuit(pursuit).GetTargetSimable()).
                GetVehicle();
        const Vector3* playerPosition =
            playerVehicle.GetPosition();
        const Vector3* targetPosition =
            targetVehicle.GetPosition();
        if (!playerPosition || !targetPosition) return;

        const float playerDistance = std::sqrt(
            DistanceSquared(*playerPosition, *targetPosition));
        if (!std::isfinite(playerDistance)) return;

        float& nearestPoliceDistance = game::Field<float>(
            soundAi,
            game::layout::SoundAiNearestCopDistance);
        if (!std::isfinite(nearestPoliceDistance) ||
            nearestPoliceDistance < 0.0f ||
            playerDistance < nearestPoliceDistance) {
            nearestPoliceDistance = playerDistance;
        }

        // +0x148 is zero-extended from the native scan's accepted-observation
        // byte at 0x721412. A PlayerCar has no AICopCar observation task, so
        // contribute its positive sight result explicitly and only once.
        if (PlayerHasPursuitSight(pursuit)) {
            auto& observationCount = game::Field<std::uint16_t>(
                soundAi,
                game::layout::SoundAiCopObservationCount);
            if (observationCount < 0xFFu) {
                ++observationCount;
            }
        }
    }

    void OnMusicFlowSetControl(
        void* musicFlow, const void* message) {
        if (!m_hooks.m_pMusicFlowSetControl) return;
        std::uint8_t overridden[0x1Cu]{};
        const void* effectiveMessage = message;
        if (m_interactiveMusic.OverridePursuitControl(
                musicFlow, message,
                overridden, sizeof(overridden))) {
            effectiveMessage = overridden;
        }
        m_hooks.m_pMusicFlowSetControl(
            musicFlow, effectiveMessage);
    }

    void OnMusicFlowStopInteractive(void* musicFlow) {
        if (!m_hooks.m_pMusicFlowStopInteractive) return;
        if (m_interactiveMusic.ShouldHoldInteractiveScore(
                musicFlow)) {
            DebugWrite(
                "blocked native MusicFlow pursuit-score stop during active police pursuit");
            return;
        }
        m_hooks.m_pMusicFlowStopInteractive(musicFlow);
    }

    void OnMusicFlowStartLicensed(
        void* musicFlow, std::uint32_t eventId) {
        if (!m_hooks.m_pMusicFlowStartLicensed) return;
        if (m_interactiveMusic.ShouldHoldInteractiveScore(
                musicFlow)) {
            char line[176]{};
            wsprintfA(
                line,
                "blocked licensed MusicFlow takeover during active police pursuit: event=%08lX",
                static_cast<DWORD>(eventId));
            DebugWrite(line);
            return;
        }
        m_hooks.m_pMusicFlowStartLicensed(
            musicFlow, eventId);
    }

    void OnEaxCopLostVisual(void* eaxCop) {
        if (!m_hooks.m_pEaxCopLostVisual) return;
        const DWORD now = GetTickCount();
        const bool explicitHold =
            m_world.m_dwSuppressLostVisualUntil != 0 &&
            static_cast<LONG>(
                m_world.m_dwSuppressLostVisualUntil - now) > 0;
        void* pursuit = m_pursuit.NativePursuit();
        const bool busted = PursuitApi::IsSupported(pursuit) &&
            (PursuitApi::IsPerpBusted(pursuit) ||
             PursuitApi::Status(pursuit) == PursuitStatus::Busted);
        const bool positivePlayerObservation =
            PlayerPursuitPresentationActive() &&
            PursuitApi::IsSupported(pursuit) &&
            !PursuitApi::IsPerpBusted(pursuit) &&
            (m_player.GetPursuitAI().canSeeTarget ||
             CAIPursuit(pursuit).IsPerpInSight());
        if (PoliceRuntimeHooksActive() &&
            (busted || explicitHold || positivePlayerObservation ||
             m_pursuit.GetTargetSelector().IsInProgress() ||
             m_pursuit.GetRadio().ShouldSuppressLostVisual(now))) {
            DebugWrite(
                positivePlayerObservation
                    ? "suppressed contradictory EAXCop LostVisual while player has direct pursuit sight"
                    : "suppressed contradictory EAXCop LostVisual during arrest/target hand-off");
            return;
        }
        m_hooks.m_pEaxCopLostVisual(eaxCop);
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

    bool ValidatePolicePlayerOwnership(
        void* playerVehicle) {
        const bool aiOwned =
            IsVehicleInCopManagerPoliceRoster(
                CopManager(),
                playerVehicle);
        if (aiOwned) {
            if (!m_player.GetDiagnostics().
                    m_bUnsafeAiRosterOwnershipLogged) {
                DebugWrite(
                    "ERROR: PlayerCar entered AICopManager AI-owned "
                    "roster; police runtime suspended");
                m_player.GetDiagnostics().
                    m_bUnsafeAiRosterOwnershipLogged = true;
            }
            return false;
        }
        m_player.GetDiagnostics().
            m_bUnsafeAiRosterOwnershipLogged = false;

        if (!ClearPlayerLocalOffenderPursuitLink(
                playerVehicle)) {
            if (!m_player.GetDiagnostics().
                    m_bOffenderPursuitIsolationFailureLogged) {
                DebugWrite(
                    "ERROR: PlayerCar offender pursuit link could "
                    "not be isolated; police runtime suspended");
                m_player.GetDiagnostics().
                    m_bOffenderPursuitIsolationFailureLogged = true;
            }
            return false;
        }
        m_player.GetDiagnostics().
            m_bOffenderPursuitIsolationFailureLogged = false;
        return true;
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
            !m_player.IsBound();
        if (m_player.IsBound() &&
            !m_player.IsBoundTo(
                playerSimable, playerVehicle)) {
            ReleasePolicePlayerRequestState();
        }

        // Never call AICopManager::OnAttached for PlayerCar. Although that is
        // the native path for AICopCar, it also inserts the local IVehicle into
        // mIVehicleList. The manager then runs AI ownership/activation methods
        // on it during Update, hiding the rendered car and disabling player
        // control. The pursuit-request branch consumes mPursuitRequestVehicle
        // directly and does not require roster membership.
        if (!m_pursuit.GetRequestTarget().BindOwner(
                playerSimable)) {
            DebugWrite(
                "failed to construct dedicated native police pursuit target");
            return false;
        }
        m_player.Bind(
            playerSimable, playerVehicle,
            m_player.GetAIObject());
        m_pursuit.PlayerTarget() =
            m_pursuit.GetRequestTarget().Get();
        m_player.GetPursuitAI().pursuitTarget =
            m_pursuit.PlayerTarget();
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
        if (m_pursuit.NativePursuit() ||
            m_pursuit.RegisteredVehicle()) {
            DetachPlayerFromPursuit();
        }
        m_player.UnbindWorldObjects();
        m_pursuit.GetRequestTarget().Reset();
        m_pursuit.PlayerTarget() = nullptr;
        m_player.GetPursuitAI().pursuitTarget = nullptr;
        m_pursuit.NativePursuit() = nullptr;
        m_pursuit.RegisteredVehicle() = nullptr;
        m_pursuit.GetSession().Reset();
        ResetPoliceBackupObservation();
        m_pursuit.NativeJoinFailed() = false;
        m_pursuit.JoinFailureUntil() = 0;
    }

    bool ShouldRetainPolicePlayerPursuitMembership(
        void* playerVehicle) {
        auto& session = m_pursuit.GetSession();
        void* pursuit = session.activePursuit;
        if (!PoliceRuntimeHooksActive() ||
            !session.OwnsPursuit(pursuit) ||
            m_pursuit.NativePursuit() != pursuit ||
            m_pursuit.RegisteredVehicle() != playerVehicle ||
            !IsReadable(playerVehicle) ||
            !PursuitApi::IsSupported(pursuit) ||
            PursuitApi::IsPerpBusted(pursuit) ||
            cpa::nfs::IsTerminalPursuitStatus(
                PursuitApi::Status(pursuit))) {
            return false;
        }

        void* target = PursuitApi::TargetSimable(
            PursuitApi::Target(pursuit));
        if (!target || target != session.activeTarget) {
            return false;
        }
        auto* currentTarget = FindPursuitTarget(target);
        return currentTarget &&
            currentTarget->worldGeneration ==
                session.activeWorldGeneration &&
            IsCurrentWorldTarget(*currentTarget);
    }

    void ReconcilePolicePlayerPursuitMembership(
        void* playerVehicle) {
        auto& pursuitAi = m_player.GetPursuitAI();
        const bool shouldRetain =
            ShouldRetainPolicePlayerPursuitMembership(
                playerVehicle);
        pursuitAi.SetNativePursuitRetention(shouldRetain);
        if (!pursuitAi.NativePursuitEndDeferred()) {
            return;
        }

        if (!shouldRetain) {
            // The task became terminal while the manager was updating. Apply
            // the deferred participant callback now so normal teardown can
            // release the completed pursuit on this same frame.
            pursuitAi.EndPursuit();
            DebugWrite(
                "accepted deferred native IPursuitAI end for completed police-player pursuit");
            return;
        }

        void* pursuit = m_pursuit.GetSession().activePursuit;
        const bool restored =
            cpa::nfs::CAIPursuit(pursuit).AddVehicle(
                playerVehicle);
        if (!restored) {
            // A failed add can mean the native list already contains the car.
            // Keep the deferred marker and retry after the next manager tick;
            // importantly, do not destroy the valid plugin-side session.
            return;
        }

        pursuitAi.ClearDeferredNativePursuitEnd();
        ClearPlayerLocalOffenderPursuitLink(playerVehicle);
        m_pursuit.NativePursuit() = pursuit;
        m_pursuit.RegisteredVehicle() = playerVehicle;
        DebugWrite(
            "PlayerCar native pursuit membership restored after reinforcement update");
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
            m_pursuit.RegisteredVehicle() == playerVehicle &&
            PursuitApi::IsSupported(m_pursuit.NativePursuit())
                ? m_pursuit.NativePursuit()
                : nullptr;

        // The native participant callback may already have ended membership.
        // Publish the arrest before the branch below drops its last reference.
        if (nativePursuit &&
            (PursuitApi::IsPerpBusted(nativePursuit) ||
             PursuitApi::Status(nativePursuit) == PursuitStatus::Busted)) {
            SynchronizePoliceRadioContext();
        }

        if (m_pursuit.NativeJoinFailed() &&
            m_pursuit.GetSession().IsJoining()) {
            auto& selector =
                m_pursuit.GetTargetSelector();
            void* previousTarget =
                selector.IsInProgress()
                    ? selector.GetPreviousTarget()
                    : nullptr;
            if (m_pursuit.PlayerTarget()) {
                Clear(m_pursuit.PlayerTarget());
            }
            m_player.GetPursuitAI().StartPatrol();
            m_pursuit.NativePursuit() = nullptr;
            m_pursuit.RegisteredVehicle() = nullptr;
            m_pursuit.GetSession().FailJoin();
            m_pursuit.JoinFailureUntil() =
                now + kPursuitJoinFailureHudMs;
            m_pursuit.NativeJoinFailed() = false;
            selector.CancelSwitch();
            if (previousTarget) {
                RestorePreviousPursuitTarget(
                    playerVehicle, PlayerSimable(),
                    previousTarget,
                    PoliceArrestRaceActive());
            }
            DebugWrite(
                previousTarget
                    ? "native target join failed; previous police pursuit restoration dispatched"
                    : "native police-player pursuit join failed");
            return;
        }

        // Joining an existing racer pursuit does not pass through the new-task
        // callsite. Resolve it from the selected offender after the manager's
        // stock update. Store it in the police-player session, never in
        // AIVehicleHuman::mPursuit (that field drives LocalPlayer's busted path).
        if (!PursuitApi::IsSupported(nativePursuit) &&
            m_pursuit.GetSession().IsJoining()) {
            void* targetVehicle = VehicleApi::Find(
                m_pursuit.GetSession().candidateTarget);
            void* targetAi =
                IsReadable(targetVehicle)
                    ? VehicleApi::Ai(targetVehicle)
                    : nullptr;
            void* targetPursuit =
                IsReadable(targetAi)
                    ? VehicleApi::AiPursuit(targetAi)
                    : nullptr;
            if (m_player.GetPursuitAI().inPursuit &&
                PursuitApi::IsSupported(targetPursuit) &&
                PursuitApi::TargetSimable(PursuitApi::Target(targetPursuit)) ==
                    m_pursuit.GetSession().candidateTarget) {
                nativePursuit = targetPursuit;
                m_pursuit.NativePursuit() = targetPursuit;
                m_pursuit.RegisteredVehicle() = playerVehicle;
                DebugWrite(
                    "PlayerCar registered with existing native racer pursuit "
                    "without LocalPlayer offender link");
            }
        }

        if (!PursuitApi::IsSupported(nativePursuit)) {
            if (m_pursuit.GetSession().IsActive()) {
                m_pursuit.GetTargetSelector().CancelSwitch();
                m_pursuit.GetSession().Finish();
                m_player.GetPursuitAI().EndPursuit();
                InterlockedCompareExchangePointer(
                    &m_pursuit.PendingVehicle(),
                    nullptr, playerVehicle);
                if (m_pursuit.PlayerTarget()) {
                    Clear(m_pursuit.PlayerTarget());
                }
                DebugWrite(
                    "native police-player pursuit ended");
            } else if (
                m_pursuit.GetSession().IsJoining() &&
                static_cast<DWORD>(
                    now -
                    m_pursuit.GetSession().joinStartedAt) >
                    4000u) {
                auto& selector =
                    m_pursuit.GetTargetSelector();
                void* previousTarget =
                    selector.IsInProgress()
                        ? selector.GetPreviousTarget()
                        : nullptr;
                m_pursuit.GetSession().FailJoin();
                selector.CancelSwitch();
                m_player.GetPursuitAI().StartPatrol();
                InterlockedCompareExchangePointer(
                    &m_pursuit.PendingVehicle(),
                    nullptr, playerVehicle);
                if (m_pursuit.PlayerTarget()) {
                    Clear(m_pursuit.PlayerTarget());
                }
                m_pursuit.JoinFailureUntil() =
                    now + kPursuitJoinFailureHudMs;
                if (previousTarget) {
                    RestorePreviousPursuitTarget(
                        playerVehicle, PlayerSimable(),
                        previousTarget,
                        PoliceArrestRaceActive());
                }
                DebugWrite(
                    previousTarget
                        ? "target join timed out; previous police pursuit restoration dispatched"
                        : "native police-player pursuit join timed out");
            }
            m_pursuit.NativePursuit() = nullptr;
            m_pursuit.RegisteredVehicle() = nullptr;
            return;
        }

        if (!m_player.GetPursuitAI().inPursuit) {
            // EndPursuit is the native participant-side lifetime signal. Do not
            // keep a stale task merely because its memory still has a valid
            // AIPursuit vtable.
            if (m_pursuit.PlayerTarget()) {
                Clear(m_pursuit.PlayerTarget());
            }
            m_player.GetPursuitAI().targetSimable = nullptr;
            m_player.GetPursuitAI().targetVehicle = nullptr;
            m_pursuit.GetSession().Finish();
            m_pursuit.GetTargetSelector().CancelSwitch();
            m_pursuit.NativePursuit() = nullptr;
            m_pursuit.RegisteredVehicle() = nullptr;
            return;
        }

        void* target =
            PursuitApi::TargetSimable(PursuitApi::Target(nativePursuit));
        void* expected =
            m_pursuit.GetSession().IsJoining()
                ? m_pursuit.GetSession().candidateTarget
                : m_pursuit.GetSession().activeTarget;
        if (!target || (expected && target != expected)) {
            const auto status =
                PursuitApi::Status(nativePursuit);
            const bool completed =
                cpa::nfs::IsCompletedPursuit(
                    status,
                    PursuitApi::IsPerpBusted(nativePursuit));

            if (completed &&
                m_pursuit.GetSession().IsActive()) {
                // Clearing/recycling the offender target is part of native
                // Busted/Evaded teardown. Keep the participant attached until
                // AIPursuit calls IPursuitAI::EndPursuit; the branch above then
                // releases only the plugin-side references.
                return;
            }

            // Fail closed. A malformed request must never turn PlayerCar into
            // the offender or leave it attached to another racer's pursuit.
            PursuitApi::RemoveVehicle(nativePursuit, playerVehicle);
            m_player.GetPursuitAI().StartPatrol();
            if (m_pursuit.PlayerTarget()) {
                Clear(m_pursuit.PlayerTarget());
            }
            m_pursuit.NativePursuit() = nullptr;
            m_pursuit.RegisteredVehicle() = nullptr;
            m_pursuit.GetSession().FailJoin();
            m_pursuit.GetTargetSelector().CancelSwitch();
            m_pursuit.JoinFailureUntil() =
                now + kPursuitJoinFailureHudMs;
            DebugWrite(
                "rejected police-player pursuit with mismatched offender");
            return;
        }

        auto* currentTarget = FindPursuitTarget(target);
        if (!currentTarget ||
            !IsCurrentWorldTarget(*currentTarget)) {
            PursuitApi::RemoveVehicle(
                nativePursuit, playerVehicle);
            m_player.GetPursuitAI().StartPatrol();
            if (m_pursuit.PlayerTarget()) {
                Clear(m_pursuit.PlayerTarget());
            }
            InterlockedCompareExchangePointer(
                &m_pursuit.PendingVehicle(),
                nullptr, playerVehicle);
            m_pursuit.GetSession().FailJoin();
            m_pursuit.NativePursuit() = nullptr;
            m_pursuit.RegisteredVehicle() = nullptr;
            m_pursuit.JoinFailureUntil() =
                now + kPursuitJoinFailureHudMs;
            DebugWrite(
                "rejected pursuit activation for stale world target");
            return;
        }

        const bool firstActivation =
            !m_pursuit.GetSession().OwnsPursuit(nativePursuit);
        if (!m_pursuit.GetSession().Activate(
                nativePursuit, target,
                currentTarget->worldGeneration)) {
            return;
        }
        m_pursuit.JoinFailureUntil() = 0;
        m_pursuit.NativePursuit() = nativePursuit;
        m_pursuit.RegisteredVehicle() = playerVehicle;
        m_pursuit.FocusTarget() = target;
        m_player.GetPursuitAI().pursuitTarget =
            PursuitApi::Target(nativePursuit);
        m_player.GetPursuitAI().targetSimable = target;
        const bool cooldown =
            PursuitApi::InCooldown(nativePursuit);
        m_pursuit.GetSession().SetCooldown(cooldown);
        const bool targetSwitchCompleted =
            m_pursuit.GetTargetSelector().
                CompleteIfMatches(target);
        if (firstActivation) {
            DebugWrite(
                "PlayerCar joined native AI-racer pursuit as police");
        }
        if (targetSwitchCompleted) {
            m_hud.GetState().m_szStatusText[0] = '\0';
            DebugWrite(
                "police-player pursuit target switch completed");
        }
    }

    bool DispatchNativeCopToSpeedingRacer(
        void* playerVehicle, void* playerSimable,
        PursuitTargetContext& offender) {
        if (!IsCurrentWorldTarget(offender)) {
            DebugWrite(
                "pursuit dispatch cancelled: target invalidated before request");
            return false;
        }
        if (!PreparePolicePlayerRequest(
                playerVehicle, playerSimable)) {
            return false;
        }

        void* playerAi = VehicleApi::Ai(playerVehicle);
        if (!IsReadable(playerAi)) return false;
        if (m_pursuit.GetSession().IsJoining() ||
            m_pursuit.GetSession().IsActive() ||
            PursuitApi::IsSupported(m_pursuit.NativePursuit()) ||
            !ClearPlayerLocalOffenderPursuitLink(playerVehicle)) {
            return false;
        }

        const CAICopManager copManager =
            CAICopManager::Get();
        if (!copManager.AllowsNewPursuits()) {
            return false;
        }
        void* nativeRequest =
            copManager.GetPursuitRequestVehicle();
        if (nativeRequest &&
            nativeRequest != playerVehicle) {
            // Another native unit owns this one-frame request slot. Keep the
            // accepted offender queued and try again after the stock manager has
            // consumed it instead of overwriting another police request.
            return false;
        }

        void* nativeTarget =
            m_pursuit.GetRequestTarget().Get();
        if (!IsReadable(nativeTarget)) {
            return false;
        }
        m_player.GetPursuitAI().StartPatrol();
        m_player.GetPursuitAI().pursuitTarget = nativeTarget;
        m_player.GetPursuitAI().targetSimable = offender.simable;
        m_player.GetPursuitAI().targetVehicle = offender.vehicle;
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
        m_pursuit.PlayerTarget() = nativeTarget;
        m_pursuit.GetSession().BeginJoin(
            playerVehicle, offender.simable,
            GetTickCount(), offender.worldGeneration);
        m_pursuit.NativeJoinFailed() = false;
        m_pursuit.JoinFailureUntil() = 0;
        m_pursuit.GetDiagnostics().m_bBrokerRearmed = false;
        m_pursuit.GetDiagnostics().m_bBrokerDeferred = false;
        InterlockedExchangePointer(
            &m_pursuit.PendingVehicle(),
            playerVehicle);
        if (!copManager.SetPursuitRequestVehicle(
                playerVehicle)) {
            Clear(nativeTarget);
            m_pursuit.PlayerTarget() = nullptr;
            m_pursuit.GetSession().FailJoin();
            InterlockedExchangePointer(
                &m_pursuit.PendingVehicle(), nullptr);
            return false;
        }
        char line[192]{};
        wsprintfA(
            line,
            "PlayerCar target armed for native pursuit request: "
            "vehicle=%p target=%p active=1",
            playerVehicle, offender.simable);
        DebugWrite(line);
        return true;
    }

    void* ResolveExistingPursuitForTarget(
        PursuitTargetContext& offender) {
        void* livePursuit =
            IsReadable(offender.vehicleAi)
                ? VehicleApi::AiPursuit(
                      offender.vehicleAi)
                : nullptr;
        void* candidates[2]{
            livePursuit,
            offender.pursuit,
        };
        for (void* pursuit : candidates) {
            if (!PursuitApi::IsSupported(pursuit) ||
                PursuitApi::TargetSimable(
                    PursuitApi::Target(pursuit)) !=
                    offender.simable ||
                cpa::nfs::IsCompletedPursuit(
                    PursuitApi::Status(pursuit),
                    PursuitApi::IsPerpBusted(pursuit))) {
                continue;
            }
            offender.pursuit = pursuit;
            return pursuit;
        }
        return nullptr;
    }

    bool JoinExistingPursuitTarget(
        void* playerVehicle, void* playerSimable,
        PursuitTargetContext& offender,
        DWORD now) {
        void* pursuit =
            ResolveExistingPursuitForTarget(offender);
        if (!pursuit ||
            !PreparePolicePlayerRequest(
                playerVehicle, playerSimable) ||
            m_pursuit.GetSession().IsJoining() ||
            m_pursuit.GetSession().IsActive() ||
            PursuitApi::IsSupported(
                m_pursuit.NativePursuit()) ||
            !ClearPlayerLocalOffenderPursuitLink(
                playerVehicle)) {
            return false;
        }

        void* pursuitTarget =
            PursuitApi::Target(pursuit);
        if (!IsReadable(pursuitTarget) ||
            PursuitApi::TargetSimable(pursuitTarget) !=
                offender.simable) {
            return false;
        }

        auto& pursuitAi =
            m_player.GetPursuitAI();
        pursuitAi.StartPatrol();
        pursuitAi.pursuitTarget = pursuitTarget;
        pursuitAi.targetSimable = offender.simable;
        pursuitAi.targetVehicle = offender.vehicle;
        m_pursuit.GetSession().BeginJoin(
            playerVehicle, offender.simable,
            now, offender.worldGeneration);
        m_pursuit.NativeJoinFailed() = false;
        m_pursuit.JoinFailureUntil() = 0;
        InterlockedExchangePointer(
            &m_pursuit.PendingVehicle(), nullptr);

        const bool added =
            CAIPursuit(pursuit).AddVehicle(
                playerVehicle);
        AcceptNativePolicePlayerRegistration(
            pursuit, playerVehicle, added);
        const bool registered =
            added &&
            m_pursuit.NativePursuit() == pursuit &&
            m_pursuit.RegisteredVehicle() ==
                playerVehicle &&
            pursuitAi.inPursuit;
        if (!registered) {
            return false;
        }

        // Complete the hand-off on this gameplay frame. Radio promotion and
        // MusicFlow run later in the same tick, so neither subsystem observes
        // the detached gap or remains bound to the previous racer.
        SynchronizePolicePlayerPursuit(
            playerVehicle, now);
        if (!m_pursuit.GetSession().OwnsPursuit(
                pursuit)) {
            return false;
        }

        char line[224]{};
        wsprintfA(
            line,
            "PlayerCar directly joined selected existing pursuit: "
            "pursuit=%p target=%p cops=%ld",
            pursuit, offender.simable,
            PursuitApi::CopCount(pursuit));
        DebugWrite(line);
        return true;
    }

    void UpdateSpeedingRacerDetection(
        void* playerVehicle, void* playerSimable, DWORD now) {
        const bool pursuitKeyDown =
            (GetAsyncKeyState(
                 m_config.m_nPursuitKey) & 0x8000) != 0;
        const bool pursuitKeyPressed =
            pursuitKeyDown &&
            !m_pursuit.GetDetection().m_bPursuitKeyWasDown;
        m_pursuit.GetDetection().m_bPursuitKeyWasDown =
            pursuitKeyDown;

        if (!m_config.m_bSpeedDetectionEnabled ||
            IsGameAudioPaused()) {
            m_pursuit.GetDetection().m_pSpeedingCandidate = nullptr;
            m_pursuit.GetDetection().m_nCandidateWorldGeneration = 0;
            m_pursuit.GetDetection().m_dwCandidateSince = 0;
            m_pursuit.GetDetection().m_dwCandidateLastSeen = 0;
            m_pursuit.GetDetection().m_pAcceptedOffender = nullptr;
            m_pursuit.GetDetection().m_nAcceptedWorldGeneration = 0;
            m_pursuit.GetSession().SelectCandidate(nullptr);
            return;
        }

        if (m_pursuit.GetSession().HasJoinFailed()) {
            if (static_cast<LONG>(
                    m_pursuit.JoinFailureUntil() - now) > 0) {
                return;
            }
            m_pursuit.GetSession().Reset();
            m_pursuit.JoinFailureUntil() = 0;
        }

        if (m_pursuit.GetSession().IsJoining() ||
            m_pursuit.GetSession().IsActive() ||
            PursuitApi::IsSupported(m_pursuit.NativePursuit())) {
            m_pursuit.GetDetection().m_pSpeedingCandidate = nullptr;
            m_pursuit.GetDetection().m_nCandidateWorldGeneration = 0;
            m_pursuit.GetDetection().m_dwCandidateSince = 0;
            m_pursuit.GetDetection().m_dwCandidateLastSeen = 0;
            m_pursuit.GetDetection().m_pAcceptedOffender = nullptr;
            m_pursuit.GetDetection().m_nAcceptedWorldGeneration = 0;
            return;
        }

        if (m_pursuit.GetDetection().m_pAcceptedOffender) {
            auto* accepted =
                FindPursuitTarget(m_pursuit.GetDetection().m_pAcceptedOffender);
            if (!accepted ||
                accepted->worldGeneration !=
                    m_pursuit.GetDetection().m_nAcceptedWorldGeneration ||
                accepted->arrestedInFreeRoam ||
                !IsCurrentWorldTarget(*accepted) ||
                VehicleApi::AbsoluteSpeed(accepted->vehicle) <
                    m_config.m_fSpeedLimit) {
                DebugWrite(
                    "accepted speeding offender is no longer eligible");
                m_pursuit.GetDetection().m_pAcceptedOffender = nullptr;
                m_pursuit.GetDetection().m_nAcceptedWorldGeneration = 0;
            } else if (
                static_cast<LONG>(
                    m_pursuit.GetDetection().m_dwNextRequest - now) <= 0 &&
                DispatchNativeCopToSpeedingRacer(
                    playerVehicle, playerSimable, *accepted)) {
                m_pursuit.FocusTarget() = accepted->simable;
                m_player.GetPursuitAI().canSeeTarget = true;
                m_player.GetPursuitAI().targetSeenAt = now;
                m_pursuit.GetDetection().m_dwNextRequest =
                    now + m_config.m_dwPursuitRequestCooldown;
                m_pursuit.GetDetection().m_pAcceptedOffender = nullptr;
                m_pursuit.GetDetection().m_nAcceptedWorldGeneration = 0;
                m_pursuit.GetDetection().m_pSpeedingCandidate = nullptr;
                m_pursuit.GetDetection().m_nCandidateWorldGeneration = 0;
                m_pursuit.GetDetection().m_dwCandidateSince = 0;
                m_pursuit.GetDetection().m_dwCandidateLastSeen = 0;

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
                    "H accepted; native police pursuit dispatched: "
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
        auto* tracked = FindPursuitTarget(m_pursuit.GetDetection().m_pSpeedingCandidate);
        if (tracked &&
            tracked->worldGeneration ==
                m_pursuit.GetDetection().m_nCandidateWorldGeneration &&
            !tracked->arrestedInFreeRoam &&
            IsCurrentWorldTarget(*tracked) &&
            VehicleApi::AbsoluteSpeed(tracked->vehicle) >=
                m_config.m_fSpeedLimit &&
            IsRacerDetected(playerVehicle, *tracked)) {
            // Do not switch between two nearby racers every refresh. Once a
            // violation is confirmed, retain that offender while it remains
            // observable; another racer is selected only after this one is lost.
            best = tracked;
            bestIsCurrentlyVisible = true;
        } else {
            float bestDistanceSquared = 3.402823466e+38F;
            for (int i = 0; i < m_pursuit.TargetCount(); ++i) {
                auto& target = m_pursuit.GetTargets()[i];
                // The player may join an already active native pursuit. Only
                // reject the exact target already owned by this PlayerCar
                // session.
                const bool alreadyRegisteredTarget =
                    PursuitApi::IsSupported(m_pursuit.NativePursuit()) &&
                    PursuitApi::TargetSimable(
                        PursuitApi::Target(m_pursuit.NativePursuit())) ==
                            target.simable;
                if (alreadyRegisteredTarget ||
                    target.arrestedInFreeRoam ||
                    VehicleApi::AbsoluteSpeed(target.vehicle) <
                        m_config.m_fSpeedLimit ||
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
            if (m_pursuit.GetDetection().m_pSpeedingCandidate &&
                static_cast<DWORD>(
                    now - m_pursuit.GetDetection().m_dwCandidateLastSeen) <
                    kSpeedingTargetLostGraceMs &&
                tracked &&
                !tracked->arrestedInFreeRoam &&
                VehicleApi::AbsoluteSpeed(tracked->vehicle) >=
                    m_config.m_fSpeedLimit) {
                // A brief FOV/range miss must not make the action prompt and
                // target label alternate. Keep the confirmed offender actionable
                // long enough for a human pursuit-key press.
                best = tracked;
            } else {
                m_pursuit.GetDetection().m_pSpeedingCandidate = nullptr;
                m_pursuit.GetDetection().m_nCandidateWorldGeneration = 0;
                m_pursuit.GetDetection().m_dwCandidateSince = 0;
                m_pursuit.GetDetection().m_dwCandidateLastSeen = 0;
                m_pursuit.GetSession().SelectCandidate(nullptr);
                return;
            }
        }
        if (m_pursuit.GetDetection().m_pSpeedingCandidate != best->simable) {
            m_pursuit.GetDetection().m_pSpeedingCandidate = best->simable;
            m_pursuit.GetDetection().m_nCandidateWorldGeneration =
                best->worldGeneration;
            m_pursuit.GetDetection().m_dwCandidateSince = now;
            m_pursuit.GetDetection().m_dwCandidateLastSeen = now;
            m_pursuit.GetSession().SelectCandidate(
                best->simable, best->worldGeneration);
            return;
        }
        if (bestIsCurrentlyVisible) {
            m_pursuit.GetDetection().m_dwCandidateLastSeen = now;
        }
        if (static_cast<DWORD>(now - m_pursuit.GetDetection().m_dwCandidateSince) <
            m_config.m_dwDetectionConfirmation) {
            return;
        }

        // Keep the action target stable while the prompt is visible. This also
        // makes multiple racers deterministic: H always selects the nearest
        // confirmed violation currently in the player's field of view.
        m_pursuit.FocusTarget() = best->simable;
        if (pursuitKeyPressed &&
            static_cast<LONG>(
                m_pursuit.GetDetection().m_dwNextRequest - now) <= 0) {
            m_pursuit.GetDetection().m_pAcceptedOffender = best->simable;
            m_pursuit.GetDetection().m_nAcceptedWorldGeneration =
                best->worldGeneration;
            DebugWrite("H pressed for speeding offender");
        }
    }

    PursuitTargetContext* FindPursuitTarget(void* simable) {
        return m_pursuit.FindTarget(simable);
    }

    void ObservePoliceRacePursuitContinuation() {
        if (!PoliceArrestRaceActive() ||
            (!m_pursuit.GetSession().IsActive() &&
             !m_pursuit.GetSession().IsJoining())) {
            return;
        }

        void* targetSimable =
            m_pursuit.GetSession().IsActive()
                ? m_pursuit.GetSession().activeTarget
                : m_pursuit.GetSession().candidateTarget;
        if (!IsReadable(targetSimable)) {
            return;
        }
        const CIVehicle vehicle =
            CSimable(targetSimable).GetVehicle();
        if (!vehicle.IsValid()) {
            return;
        }
        const PursuitTargetContext* target =
            FindPursuitTarget(targetSimable);
        const Vector3* position = vehicle.GetPosition();
        m_pursuitContinuation.Observe(
            targetSimable,
            vehicle.GetName(),
            target ? target->raceIndex : -1,
            position ? &position->x : nullptr,
            m_player.GetPursuitAI().canSeeTarget,
            m_player.GetPursuitAI().
                withinEngagementRadius);
    }

    bool SuspendPoliceRacePursuit(
        EPolicePursuitTransitionReason reason,
        DWORD now) {
        ObservePoliceRacePursuitContinuation();
        if (!m_pursuitContinuation.Suspend(
                reason,
                m_lifecycle.GetWorldGeneration(),
                now)) {
            return false;
        }

        DebugWrite(
            reason ==
                    EPolicePursuitTransitionReason::
                        RaceCompleted
                ? "police pursuit suspended across race results"
                : "police pursuit suspended across race exit");
        return true;
    }

    PursuitTargetContext*
    ResolveContinuedPursuitTarget() {
        if (!m_pursuitContinuation.IsResolving()) {
            return nullptr;
        }

        const auto& snapshot =
            m_pursuitContinuation.GetSnapshot();
        PursuitTargetContext* best = nullptr;
        float bestDistanceSquared =
            3.402823466e+38F;
        const Vector3 previousPosition{
            snapshot.m_fPositionX,
            snapshot.m_fPositionY,
            snapshot.m_fPositionZ};
        for (int index = 0;
             index < m_pursuit.TargetCount();
             ++index) {
            auto& target =
                m_pursuit.GetTargets()[index];
            if (!IsCurrentWorldTarget(target)) {
                continue;
            }
            const CIVehicle vehicle(target.vehicle);
            const Vector3* position =
                vehicle.GetPosition();
            if (!m_pursuitContinuation.Matches(
                    target.simable,
                    vehicle.GetName(),
                    position ? &position->x : nullptr,
                    kPursuitContinuationResolveRangeMeters *
                        kPursuitContinuationResolveRangeMeters)) {
                continue;
            }
            if (target.simable ==
                snapshot.m_pTransientSimable) {
                return &target;
            }
            const float distanceSquared =
                snapshot.m_bHasPosition && position
                    ? DistanceSquared(
                          previousPosition,
                          *position)
                    : target.distanceToPlayerSquared;
            if (!best ||
                distanceSquared < bestDistanceSquared) {
                best = &target;
                bestDistanceSquared = distanceSquared;
            }
        }
        return best;
    }

    bool UpdateContinuedPursuit(
        void* playerVehicle,
        void* playerSimable,
        DWORD now) {
        const CRaceStatus raceStatus =
            CRaceStatus::Get();
        if (!raceStatus.IsFreeroam() ||
            !m_pursuitContinuation.IsPending()) {
            return false;
        }

        if (m_pursuitContinuation.IsSuspended()) {
            // A post-race frontend can replace the gameplay HUD without
            // exposing an intermediate loading tick. Treat the first driving
            // Free Roam tick as a new logical world even when PlayerCar kept
            // the same native address.
            if (!m_pursuitContinuation.BeginResolve(
                    m_lifecycle.GetWorldGeneration(),
                    now)) {
                return true;
            }
            SetPolicePlayerMinimapClassification(true);
            DebugWrite(
                "resolving suspended police pursuit in Free Roam");
        }

        if (m_pursuitContinuation.IsJoinPending()) {
            void* continuedTarget =
                m_pursuitContinuation.GetSnapshot().
                    m_pResolvedSimable;
            if (m_pursuit.GetSession().IsActive() &&
                m_pursuitContinuation.IsJoinedTarget(
                    m_pursuit.GetSession().activeTarget)) {
                m_pursuitContinuation.Complete();
                DebugWrite(
                    "police pursuit continued after race transition");
                return false;
            }
            if (m_pursuit.GetSession().HasJoinFailed() ||
                m_pursuit.NativeJoinFailed()) {
                if (static_cast<LONG>(
                        m_pursuit.JoinFailureUntil() -
                        now) > 0) {
                    return true;
                }
                m_pursuit.GetSession().Reset();
                m_pursuit.NativeJoinFailed() = false;
                m_pursuit.JoinFailureUntil() = 0;
                m_pursuitContinuation.ReturnToResolve();
                DebugWrite(
                    "retrying continued police pursuit join");
            } else if (
                !m_pursuit.GetSession().IsJoining() &&
                (!m_pursuit.GetSession().IsActive() ||
                 m_pursuit.GetSession().activeTarget !=
                     continuedTarget)) {
                m_pursuitContinuation.ReturnToResolve();
            } else {
                return true;
            }
        }

        if (m_pursuitContinuation.HasResolveTimedOut(
                now,
                kPursuitContinuationResolveTimeoutMs)) {
            m_pursuitContinuation.Reset();
            DebugWrite(
                "continued police pursuit cancelled: "
                "suspect did not enter Free Roam world");
            return false;
        }

        PursuitTargetContext* target =
            ResolveContinuedPursuitTarget();
        if (!target) {
            return true;
        }

        m_pursuit.FocusTarget() = target->simable;
        m_pursuit.GetDetection().
            m_pAcceptedOffender = nullptr;
        m_pursuit.GetDetection().
            m_nAcceptedWorldGeneration = 0;
        if (!DispatchNativeCopToSpeedingRacer(
                playerVehicle,
                playerSimable,
                *target)) {
            return true;
        }
        m_pursuitContinuation.MarkJoinPending(
            target->simable);
        m_hud.GetState().m_szStatusText[0] = '\0';
        DebugWrite(
            "continued suspect dispatched to PlayerCar "
            "without a new manual request");
        return true;
    }

    bool IsSelectablePursuitTarget(
        const PursuitTargetContext& target,
        bool policeRace) {
        if (target.arrestedInFreeRoam ||
            !IsCurrentWorldTarget(target)) {
            return false;
        }

        if (policeRace) {
            if (IsResolvedRaceOpponent(target.simable)) {
                return false;
            }
            if (!PursuitApi::IsSupported(target.pursuit)) {
                return true;
            }
            if (PursuitApi::TargetSimable(
                    PursuitApi::Target(target.pursuit)) !=
                    target.simable ||
                cpa::nfs::IsCompletedPursuit(
                    PursuitApi::Status(target.pursuit),
                    PursuitApi::IsPerpBusted(target.pursuit))) {
                return false;
            }

            // After PlayerCar detaches, AIVehicle can retain the old
            // AIPursuit pointer for several manager ticks even though its
            // contingent is empty. AICopManager will not consume a new-player
            // request against that orphan and the switch otherwise waits for
            // the full join timeout. Skip it until the manager recycles the
            // task or another native cop makes the pursuit joinable again.
            return PursuitApi::CopCount(target.pursuit) > 0;
        }

        if (!PursuitApi::IsSupported(target.pursuit) ||
            PursuitApi::TargetSimable(
                PursuitApi::Target(target.pursuit)) !=
                target.simable) {
            return false;
        }
        return !cpa::nfs::IsCompletedPursuit(
            PursuitApi::Status(target.pursuit),
            PursuitApi::IsPerpBusted(target.pursuit));
    }

    PursuitTargetContext* SelectNextPursuitTarget(
        bool policeRace) {
        const int targetCount = m_pursuit.TargetCount();
        if (targetCount < 2) {
            return nullptr;
        }

        void* anchor =
            m_pursuit.GetTargetSelector().HasRequest()
                ? m_pursuit.GetTargetSelector().
                      GetRequestedTarget()
                : m_pursuit.GetSession().activeTarget;
        int anchorIndex = -1;
        for (int i = 0; i < targetCount; ++i) {
            if (m_pursuit.GetTargets()[i].simable == anchor) {
                anchorIndex = i;
                break;
            }
        }

        for (int offset = 1; offset <= targetCount; ++offset) {
            const int index =
                (anchorIndex + offset + targetCount) %
                targetCount;
            auto& target = m_pursuit.GetTargets()[index];
            if (target.simable !=
                    m_pursuit.GetSession().activeTarget &&
                IsSelectablePursuitTarget(
                    target, policeRace)) {
                return &target;
            }
        }
        return nullptr;
    }

    void RestorePreviousPursuitTarget(
        void* playerVehicle,
        void* playerSimable,
        void* previousTarget,
        bool policeRace) {
        auto* previous =
            FindPursuitTarget(previousTarget);
        if (!previous ||
            !IsSelectablePursuitTarget(
                *previous, policeRace) ||
            !(ResolveExistingPursuitForTarget(*previous)
                  ? JoinExistingPursuitTarget(
                        playerVehicle,
                        playerSimable,
                        *previous,
                        GetTickCount())
                  : DispatchNativeCopToSpeedingRacer(
                        playerVehicle,
                        playerSimable,
                        *previous))) {
            DebugWrite(
                "police-player target switch rollback "
                "could not restore previous pursuit");
            return;
        }

        m_pursuit.FocusTarget() = previousTarget;
        DebugWrite(
            "police-player target switch rolled back "
            "to previous pursuit");
    }

    void UpdatePursuitTargetSelection(
        void* playerVehicle,
        void* playerSimable,
        bool policeRace,
        DWORD now) {
        auto& selector =
            m_pursuit.GetTargetSelector();
        const bool keyDown =
            m_config.m_nNextTargetKey > 0 &&
            (GetAsyncKeyState(
                 m_config.m_nNextTargetKey) &
             0x8000) != 0;
        const bool keyPressed =
            selector.ObserveNextKey(keyDown);

        if (IsGameAudioPaused()) {
            return;
        }

        if (keyPressed && !selector.HasRequest()) {
            if (!m_pursuit.GetSession().IsActive() ||
                !PlayerPursuitPresentationActive()) {
                DebugWrite(
                    "target switch ignored outside an "
                    "active police pursuit");
            } else if (
                auto* nextTarget =
                    SelectNextPursuitTarget(
                        policeRace)) {
                void* previousTarget =
                    m_pursuit.GetSession().activeTarget;
                if (selector.RequestSwitch(
                        previousTarget,
                        nextTarget->simable,
                        now)) {
                    m_world.m_dwSuppressLostVisualUntil =
                        now + kLostVisualHandoffSuppressionMs;
                    char line[192]{};
                    wsprintfA(
                        line,
                        "police-player target switch requested: "
                        "previous=%p next=%p",
                        previousTarget,
                        nextTarget->simable);
                    DebugWrite(line);
                }
            } else {
                DebugWrite(
                    "target switch ignored: no other "
                    "eligible pursued racer");
            }
        }

        if (!selector.HasRequest()) {
            return;
        }
        if (!m_pursuit.GetSession().IsActive()) {
            if (!selector.IsInProgress()) {
                selector.CancelSwitch();
            }
            return;
        }
        if (selector.IsInProgress()) {
            return;
        }
        if (static_cast<DWORD>(
                now - selector.GetRequestedAt()) >
            kTargetSwitchRequestTimeoutMs) {
            selector.CancelSwitch();
            DebugWrite(
                "police-player target switch request timed out");
            return;
        }

        auto* requested = FindPursuitTarget(
            selector.GetRequestedTarget());
        if (!requested ||
            !IsSelectablePursuitTarget(
                *requested, policeRace)) {
            selector.CancelSwitch();
            DebugWrite(
                "police-player target switch cancelled: "
                "requested racer is no longer eligible");
            return;
        }

        void* existingPursuit =
            ResolveExistingPursuitForTarget(
                *requested);
        const CAICopManager copManager =
            CAICopManager::Get();
        void* nativeRequest =
            copManager.GetPursuitRequestVehicle();
        if (!existingPursuit &&
            (!copManager.AllowsNewPursuits() ||
             (nativeRequest &&
              nativeRequest != playerVehicle))) {
            // Preserve the old pursuit until the stock one-frame request
            // slot becomes available. This prevents a visible patrol gap.
            return;
        }
        if (!PreparePolicePlayerRequest(
                playerVehicle, playerSimable)) {
            selector.CancelSwitch();
            return;
        }

        void* previousTarget =
            selector.GetPreviousTarget();
        void* previousPursuit =
            m_pursuit.NativePursuit();
        m_pursuit.GetRadio().BeginTargetSwitch(
            previousPursuit, now);
        m_pursuit.GetBullhorn().Clear();
        m_pursuit.GetDiagnostics().
            m_pRadioPromotedPursuit = nullptr;
        m_pursuit.GetDiagnostics().
            m_pRadioPromotionFailure = nullptr;
        m_pursuit.GetDiagnostics().
            m_pBullhornFailure = nullptr;
        ResetBustedAiStopState();
        DetachPlayerFromPursuit(true);
        selector.MarkDispatched();

        const bool dispatched =
            existingPursuit
                ? JoinExistingPursuitTarget(
                      playerVehicle,
                      playerSimable,
                      *requested,
                      now)
                : DispatchNativeCopToSpeedingRacer(
                      playerVehicle,
                      playerSimable,
                      *requested);
        if (!dispatched) {
            copManager.ClearPursuitRequestVehicleIf(
                playerVehicle);
            InterlockedExchangePointer(
                &m_pursuit.PendingVehicle(), nullptr);
            DetachPlayerFromPursuit();
            selector.CancelSwitch();
            RestorePreviousPursuitTarget(
                playerVehicle,
                playerSimable,
                previousTarget,
                policeRace);
            DebugWrite(
                "police-player target switch dispatch failed");
            return;
        }

        m_hud.GetState().m_szStatusText[0] = '\0';
        DebugWrite(
            "police-player detached from previous pursuit "
            "and dispatched to selected target");
    }

    void RefreshPursuitTargets(
        void* playerVehicle, void* playerSimable) {
        PursuitTargetContext refreshed[kMaxRaceEntries]{};
        int refreshedCount = 0;
        const std::uint32_t worldGeneration =
            m_lifecycle.GetWorldGeneration();
        const CRaceStatus race = CRaceStatus::Get();
        if (!race.IsValid()) {
            m_pursuit.TargetCount() = 0;
            m_pursuit.FocusTarget() = nullptr;
            return;
        }
        const CIVehicle player(playerVehicle);
        const Vector3* playerPosition =
            player.GetPosition();
        const int count = race.GetRacerCount();
        for (int i = 0; i < count; ++i) {
            const auto racer = race.GetRacer(i);
            void* simable = racer.GetSimable();
            if (!simable || simable == playerSimable) continue;
            const CIVehicle vehicle =
                CSimable(simable).GetVehicle();
            if (!vehicle.IsValid() ||
                !vehicle.IsActive() ||
                vehicle.IsDestroyed() ||
                !racer.IsAvailablePursuitTarget() ||
                m_race.IsArrestedOpponent(
                    race.GetParameters(), simable) ||
                m_race.IsFinishedOpponent(
                    race.GetParameters(), simable)) {
                continue;
            }
            auto& target = refreshed[refreshedCount++];
            target.simable = simable;
            target.vehicle = vehicle.GetNativeObject();
            target.worldGeneration = worldGeneration;
            target.source = EPursuitTargetSource::Race;
            const auto* previous = PreviousTarget(
                simable, target.vehicle,
                worldGeneration);
            target.stableRefreshCount =
                previous &&
                        previous->source ==
                            EPursuitTargetSource::Race
                    ? previous->stableRefreshCount + 1u
                    : 1u;
            if (previous && previous->source == EPursuitTargetSource::Race)
                target.lastPursuitHeat = previous->lastPursuitHeat;
            target.raceIndex = i;
            const CAIVehicle ai = vehicle.GetAI();
            target.vehicleAi = ai.GetNativeObject();
            target.pursuit =
                ai.GetPursuit().GetNativeObject();
            const Vector3* position =
                vehicle.GetPosition();
            if (playerPosition && position) {
                target.distanceToPlayerSquared =
                    DistanceSquared(*playerPosition, *position);
            }
        }

        for (int i = 0; i < kMaxRaceEntries; ++i) {
            m_pursuit.GetTargets()[i] =
                i < refreshedCount
                    ? refreshed[i]
                    : PursuitTargetContext{};
        }
        m_pursuit.TargetCount() = refreshedCount;

        if (!FindPursuitTarget(m_pursuit.FocusTarget())) {
            if (m_pursuit.FocusTarget()) {
                DebugWrite(
                    "focus racer left the pursuit; selecting another");
            }
            m_pursuit.FocusTarget() = nullptr;
            float nearest = 3.402823466e+38F;
            for (int i = 0; i < m_pursuit.TargetCount(); ++i) {
                if (m_pursuit.GetTargets()[i].distanceToPlayerSquared < nearest) {
                    nearest =
                        m_pursuit.GetTargets()[i].distanceToPlayerSquared;
                    m_pursuit.FocusTarget() = m_pursuit.GetTargets()[i].simable;
                }
            }
            if (m_pursuit.FocusTarget()) {
                DebugWrite(
                    "selected stable AI racer as HUD pursuit focus");
            }
        }
    }

    void* SelectStableRacer(void* playerVehicle) {
        if (FindPursuitTarget(m_pursuit.FocusTarget())) return m_pursuit.FocusTarget();
        RefreshPursuitTargets(playerVehicle, PlayerSimable());
        return m_pursuit.FocusTarget();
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

    bool IsTargetPresentInCurrentComponents(
        const PursuitTargetContext& target) {
        if (!target.simable || !target.vehicle) {
            return false;
        }
        int componentCount = 0;
        auto** components =
            ActiveVehicleComponents(&componentCount);
        for (int index = 0;
             components && index < componentCount;
             ++index) {
            auto* component = components[index];
            if (!IsReadable(
                    component,
                    game::ActiveVehicleAudioComponent::
                        MinimumReadableSize)) {
                continue;
            }
            auto* body = component->Vehicle();
            if (!IsReadable(
                    body,
                    game::PhysicsVehicle::MinimumReadableSize) ||
                body->Simable() != target.simable) {
                continue;
            }

            // Only dereference Simable after an active world component has
            // proved that the address belongs to this generation.
            const CIVehicle liveVehicle =
                CSimable(target.simable).GetVehicle();
            return liveVehicle.IsValid() &&
                liveVehicle.GetNativeObject() == target.vehicle &&
                liveVehicle.IsActive() &&
                !liveVehicle.IsDestroyed();
        }
        return false;
    }

    bool IsCurrentWorldTarget(
        const PursuitTargetContext& target,
        bool requireStable = true) {
        if (target.worldGeneration == 0 ||
            target.worldGeneration !=
                m_lifecycle.GetWorldGeneration() ||
            target.source == EPursuitTargetSource::Unknown ||
            (requireStable &&
             target.source == EPursuitTargetSource::FreeRoam &&
             target.stableRefreshCount <
                 kStableFreeRoamTargetRefreshes)) {
            return false;
        }
        return IsTargetPresentInCurrentComponents(target);
    }

    const PursuitTargetContext* PreviousTarget(
        void* simable, void* vehicle,
        std::uint32_t worldGeneration) {
        auto* previous = FindPursuitTarget(simable);
        return previous && previous->vehicle == vehicle &&
                previous->worldGeneration == worldGeneration
            ? previous
            : nullptr;
    }

    bool VehicleCanBePursued(void* vehicle) {
        return CIVehicle(vehicle).FindInterface(
                   game::address::function::
                       GetPerpetratorInterfaceHandle) != nullptr;
    }

    void RefreshFreeRoamTargets(
        void* playerVehicle, void* playerSimable) {
        PursuitTargetContext refreshed[kMaxRaceEntries]{};
        int refreshedCount = 0;
        const DWORD now = GetTickCount();
        const std::uint32_t worldGeneration =
            m_lifecycle.GetWorldGeneration();
        int componentCount = 0;
        auto** components =
            ActiveVehicleComponents(&componentCount);
        const Vector3* playerPosition =
            CIVehicle(playerVehicle).GetPosition();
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

            const CIVehicle vehicle =
                CSimable(simable).GetVehicle();
            const auto* previous = PreviousTarget(
                simable, vehicle.GetNativeObject(), worldGeneration);
            const bool retainedArrest = previous && previous->arrestedInFreeRoam;
            if (!vehicle.IsValid() ||
                !vehicle.IsActive() ||
                vehicle.IsDestroyed() ||
                vehicle.IsPoliceVehicle() ||
                (!retainedArrest && !VehicleCanBePursued(
                    vehicle.GetNativeObject()))) {
                continue;
            }
            auto& target = refreshed[refreshedCount];
            target.simable = simable;
            target.vehicle = vehicle.GetNativeObject();
            target.worldGeneration = worldGeneration;
            target.source = EPursuitTargetSource::FreeRoam;
            const bool sameFreeRoamTarget =
                previous &&
                previous->source ==
                    EPursuitTargetSource::FreeRoam;
            target.stableRefreshCount =
                sameFreeRoamTarget
                    ? previous->stableRefreshCount + 1u
                    : 1u;
            if (sameFreeRoamTarget) {
                target.lastPursuitHeat = previous->lastPursuitHeat;
                target.arrestedInFreeRoam =
                    previous->arrestedInFreeRoam;
                target.arrestStopApplied =
                    previous->arrestStopApplied;
                target.arrestPhysicsApplied =
                    previous->arrestPhysicsApplied;
                target.arrestedAt = previous->arrestedAt;
                target.despawnRequested = previous->despawnRequested;
                target.nextArrestStopEnforcement =
                    previous->nextArrestStopEnforcement;
            }
            const float speed =
                VehicleApi::AbsoluteSpeed(target.vehicle);
            if (!target.arrestedInFreeRoam &&
                std::isfinite(speed) &&
                speed >= m_config.m_fSpeedLimit) {
                target.speedingSince =
                    sameFreeRoamTarget &&
                            previous->speedingSince != 0
                        ? previous->speedingSince
                        : now;
                target.violationLastSeen = now;
                target.actionableViolation =
                    target.stableRefreshCount >=
                        kStableFreeRoamTargetRefreshes &&
                    static_cast<DWORD>(
                        now - target.speedingSince) >=
                        m_config.m_dwDetectionConfirmation;
            }
            target.raceIndex = refreshedCount;
            const CAIVehicle ai = vehicle.GetAI();
            target.vehicleAi = ai.GetNativeObject();
            target.pursuit =
                ai.GetPursuit().GetNativeObject();
            const Vector3* position =
                vehicle.GetPosition();
            if (playerPosition && position) {
                target.distanceToPlayerSquared =
                    DistanceSquared(*playerPosition, *position);
            }
            ++refreshedCount;
        }

        for (int i = 0; i < kMaxRaceEntries; ++i) {
            m_pursuit.GetTargets()[i] =
                i < refreshedCount
                    ? refreshed[i]
                    : PursuitTargetContext{};
        }
        m_pursuit.TargetCount() = refreshedCount;
        const auto* focused =
            FindPursuitTarget(m_pursuit.FocusTarget());
        if (!focused || focused->arrestedInFreeRoam) {
            m_pursuit.FocusTarget() = nullptr;
        }
    }

    void SynchronizeRacerHeat()
    {
        const CRaceStatus race =
            CRaceStatus::Get();
        const bool raceContext =
            race.IsRacing();
        const auto update =
            m_racerHeat.Synchronize(
                m_pursuit.GetTargets(),
                m_pursuit.TargetCount(),
                raceContext,
                raceContext
                    ? race.GetMaximumHeatLevel()
                    : 0.0f);
        if (update.m_nAssigned > 0 || update.m_nRangesUpdated > 0)
        {
            char line[224]{};
            wsprintfA(
                line,
                "AI racer Heat synchronized: "
                "assigned=%ld rangesUpdated=%ld unchanged=%ld unavailable=%ld "
                "failed=%ld context=%s",
                update.m_nAssigned,
                update.m_nRangesUpdated,
                update.m_nUnchanged,
                update.m_nUnavailable,
                update.m_nFailed,
                raceContext ? "race" : "freeroam");
            DebugWrite(line);
        }
    }

    bool IsPoliceVehicle(void* vehicle, void* ai) {
        return ai &&
            (VehicleApi::IsPoliceAi(ai) ||
             VehicleApi::IsPoliceName(
                 VehicleApi::Name(vehicle)));
    }


    PursuitTargetContext* SelectBalancedTarget(
        void* copVehicle,
        bool actionableViolationOnly = false) {
        const Vector3* copPosition = VehicleApi::Position(copVehicle);
        PursuitTargetContext* best = nullptr;
        float bestDistance = 3.402823466e+38F;
        const float maximumDistanceSquared =
            m_config.m_fDetectionRange *
            m_config.m_fDetectionRange;
        for (int i = 0; i < m_pursuit.TargetCount(); ++i) {
            auto& target = m_pursuit.GetTargets()[i];
            if (target.arrestedInFreeRoam ||
                !IsCurrentWorldTarget(target)) {
                continue;
            }
            const bool hasOwnPursuit = PursuitApi::IsSupported(target.pursuit) &&
                PursuitApi::TargetSimable(
                    PursuitApi::Target(target.pursuit)) ==
                    target.simable;
            const auto status = hasOwnPursuit
                ? PursuitApi::Status(target.pursuit) : PursuitStatus::Unknown;
            if (hasOwnPursuit &&
                cpa::nfs::IsCompletedPursuit(
                    status,
                    PursuitApi::IsPerpBusted(target.pursuit))) {
                continue;
            }
            const bool joiningActivePursuit = hasOwnPursuit &&
                (status == PursuitStatus::InitialChase ||
                 status == PursuitStatus::BackupRequested);
            // The two-car limit governs starting enforcement, not joining
            // an existing chase. An actively pursued racer need not commit
            // another speeding violation in front of each passing patrol.
            if (actionableViolationOnly && !joiningActivePursuit &&
                ((target.source == EPursuitTargetSource::FreeRoam &&
                  !target.actionableViolation) ||
                 target.assignedCops >= kMaximumAutomaticallyAssignedCopsPerTarget)) {
                continue;
            }
            const Vector3* targetPosition = VehicleApi::Position(target.vehicle);
            const float distance =
                copPosition && targetPosition
                    ? DistanceSquared(*copPosition, *targetPosition)
                    : target.distanceToPlayerSquared;
            if (actionableViolationOnly &&
                distance > maximumDistanceSquared) {
                continue;
            }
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
        if (!ai || !target || !m_hooks.m_pSetCopGoal ||
            !IsCurrentWorldTarget(*target)) return;
        ++target->assignedCops;
        auto* goal = static_cast<std::uint8_t*>(ai) +
            game::layout::AiCopPursuitInterfaceDelta;
        m_hooks.m_pSetCopGoal(goal, nullptr, target->simable);
    }

    void RefreshNativePursuitState() {
        for (int i = 0; i < m_pursuit.TargetCount(); ++i) {
            auto& target = m_pursuit.GetTargets()[i];
            if (!target.pursuit) continue;
            // Preserve the last live level before native arrest cleanup changes Heat.
            if (!cpa::nfs::IsCompletedPursuit(PursuitApi::Status(target.pursuit),
                    PursuitApi::IsPerpBusted(target.pursuit))) {
                const float heat = cpa::nfs::CPerpetrator::Find(CIVehicle(target.vehicle)).GetHeat();
                if (std::isfinite(heat) && heat >= 1.0f) target.lastPursuitHeat = heat;
            }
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
            const float elapsedSeconds =
                PursuitApi::ElapsedSeconds(target.pursuit);
            target.pursuitElapsedSeconds =
                std::isfinite(elapsedSeconds) &&
                        elapsedSeconds >= 0.0f
                    ? elapsedSeconds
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
        for (int i = 0; i < m_pursuit.TargetCount(); ++i) {
            m_pursuit.GetTargets()[i].assignedCops = 0;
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
            if (simable == playerSimable ||
                !IsPoliceVehicle(vehicle, ai)) continue;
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
            if (simable == playerSimable ||
                !IsPoliceVehicle(vehicle, ai)) continue;
            ++policeCount;

            void* personalTarget = VehicleApi::AiPersonalTarget(ai);
            void* assignedSimable = PursuitApi::TargetSimable(personalTarget);
            if (!assignedSimable) {
                // Join a nearby active chase, or start enforcement for a
                // confirmed violation. Ordinary traffic never activates a patrol.
                auto* offender =
                    SelectBalancedTarget(vehicle, true);
                if (offender) {
                    AssignCopGoal(ai, offender);
                }
                continue;
            }
            const auto* assignedTarget =
                FindPursuitTarget(assignedSimable);
            if (assignedTarget &&
                !assignedTarget->arrestedInFreeRoam) {
                continue;
            }
            if (!assignedTarget &&
                assignedSimable != playerSimable &&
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

        if (m_config.m_bDebugLog &&
            (policeCount != m_pursuit.GetDiagnostics().m_nLastCopCount ||
             m_pursuit.TargetCount() != m_pursuit.GetDiagnostics().m_nLastTargetCount)) {
            char line[160]{};
            wsprintfA(
                line,
                "pursuit registry: racers=%ld police=%ld",
                m_pursuit.TargetCount(), policeCount);
            DebugWrite(line);
            m_pursuit.GetDiagnostics().m_nLastCopCount = policeCount;
            m_pursuit.GetDiagnostics().m_nLastTargetCount = m_pursuit.TargetCount();
        }
        RefreshNativePursuitState();
    }

    void RetargetAllCops(
        void* playerVehicle, void* playerSimable, void* racer) {
        (void)playerVehicle;
        void* pursuit =
            PursuitApi::IsSupported(m_pursuit.NativePursuit())
                ? m_pursuit.NativePursuit()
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
        if (m_world.m_bAbilityPatchesInstalled || m_world.m_nAbilityPatchAttempts >= 10) return;
        const DWORD now = GetTickCount();
        if (static_cast<LONG>(m_world.m_dwNextAbilityPatchAttempt - now) > 0) return;
        m_world.m_dwNextAbilityPatchAttempt = now + 1000;
        ++m_world.m_nAbilityPatchAttempts;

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

        for (auto& binding : m_config.m_abilityKeys) {
            binding.instruction = FindAbilityKeyInstruction(
                reworkBase, imageSize,
                static_cast<std::uint8_t>(binding.originalKey),
                static_cast<std::uint8_t>(binding.configuredKey));
            if (!binding.instruction) {
                if (!m_world.m_bAbilityPatchMismatchLogged) {
                    DebugWrite(
                        "Rework Extras ability keys not unpacked yet; retrying scan");
                    m_world.m_bAbilityPatchMismatchLogged = true;
                }
                return;
            }
        }

        for (const auto& binding : m_config.m_abilityKeys) {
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
        m_world.m_bAbilityPatchesInstalled = true;
        DebugWrite("Rework Extras police ability keys patched from INI");
    }

    void SetPolicePlayerMinimapClassification(bool enabled) {
        if (!m_hud.SetPoliceMinimapEnabled(enabled)) return;
        DebugWrite(
            enabled
                ? "local player minimap marker styled as police"
                : "normal player minimap marker restored");
    }

    void ApplyPolicePlayerMinimapStyle(
        CHudMinimap& minimap) {
        const bool styledMarker =
            m_hud.ApplyPoliceMinimapStyle(
                minimap,
                PolicePlayerEmergencyEquipmentActive());
        if (styledMarker &&
            !m_hud.GetState().m_bMinimapStyleLogged) {
            DebugWrite(
                "dedicated local-player minimap marker recolored as police");
            m_hud.GetState().m_bMinimapStyleLogged = true;
        }
    }

    static void CPA_THISCALL HookRacerDriveTaskUpdate(void* task, float dt) {
        auto& self = Instance();
        // 0x418DF0 stores IVehicle at task+0x3C; 0x42EEAC stores
        // Simable::GetRigidBody() at task+0x48. No task pointers are retained.
        if (cpa::GameMemory::IsReadable(task, 0x4C)) {
            void* vehicle = game::Field<void*>(task, 0x3C);
            for (int i = 0; i < self.m_pursuit.TargetCount(); ++i) {
                auto& target = self.m_pursuit.GetTargets()[i];
                if (target.vehicle != vehicle || !target.arrestedInFreeRoam ||
                    !self.IsCurrentWorldTarget(target, false)) continue;

                // ForceStop's InstantStop consumer is InputPlayer, not this AI.
                // Apply the same native rigid-body operations explicitly and
                // omit the driving calculation that would accelerate the racer.
                void* body = game::Field<void*>(task, 0x48);
                using SetVectorFn = void(CPA_THISCALL*)(void*, const Vector3*);
                const auto setAngular = cpa::GameMemory::VirtualFunction<SetVectorFn>(body, 25);
                const auto setLinear = cpa::GameMemory::VirtualFunction<SetVectorFn>(body, 24);
                if (setAngular && setLinear &&
                    cpa::GameMemory::IsExecutableAddress(reinterpret_cast<void*>(setAngular)) &&
                    cpa::GameMemory::IsExecutableAddress(reinterpret_cast<void*>(setLinear))) {
                    const Vector3 zero{};
                    // Matches native 0x68D014..0x68D03D, including call order.
                    setAngular(body, &zero);
                    setLinear(body, &zero);
                    if (!target.arrestPhysicsApplied) {
                        char line[192]{};
                        wsprintfA(line,
                            "FREE ROAM arrest physics applied: vehicle=%p task=%p body=%p; driving task suppressed",
                            vehicle, task, body);
                        self.DebugWrite(line);
                        target.arrestPhysicsApplied = true;
                    }
                }
                return;
            }
        }
        using UpdateFn = void(CPA_THISCALL*)(void*, float);
        reinterpret_cast<UpdateFn>(cpa::GameMemory::Rebase(
            game::address::function::RacerDriveTaskUpdate))(task, dt);
    }

    bool InstallOffRoadPerpetratorGuard() {
        if (m_hooks.m_pOffRoadPerpetratorGuard) return true;
        constexpr auto site = game::address::callsite::OffRoadTargetInterfaces;
        auto* code = reinterpret_cast<std::uint8_t*>(Rebase(site));
        auto* fallback = reinterpret_cast<std::uint8_t*>(
            Rebase(game::address::callsite::OffRoadDirectionReturn));
        if (!cpa::GameMemory::IsExecutableAddress(code) ||
            !IsReadable(code, sizeof(kExpectedOffRoadTargetInterfaces)) ||
            std::memcmp(code, kExpectedOffRoadTargetInterfaces,
                sizeof(kExpectedOffRoadTargetInterfaces)) != 0 ||
            !cpa::GameMemory::IsExecutableAddress(fallback) ||
            !IsReadable(fallback, sizeof(kExpectedOffRoadDirectionReturn)) ||
            std::memcmp(fallback, kExpectedOffRoadDirectionReturn,
                sizeof(kExpectedOffRoadDirectionReturn)) != 0) {
            DebugWrite("unsupported off-road pursuit profile code; null perpetrator guard disabled");
            return false;
        }
        // Guard immediately after the target's IPerpetrator lookup. The old
        // missing-attribute fallback at 420740 still dereferenced null EBP at
        // 420AC3 and 420AFA (Wine crash, 2026-09-10). Without an offender
        // interface, return target position minus our position, skipping all
        // offender-specific prediction and road-nav updates for this tick.
        // At 420503: target position = [esp+10..18], own = [esp+68..70],
        // output pointer = [esp+A0]; EBX/EBP/ESI/EDI are saved, x87 is empty.
        constexpr std::uint8_t nullTarget[] = {
            0x8B,0x84,0x24,0xA0,0,0,0,       // mov eax,[esp+A0]
            0xD9,0x44,0x24,0x10,              // fld target.x
            0xD8,0x64,0x24,0x68,0xD9,0x18,   // fsub own.x; fstp [eax]
            0xD9,0x44,0x24,0x14,              // fld target.y
            0xD8,0x64,0x24,0x6C,0xD9,0x58,0x04,
            0xD9,0x44,0x24,0x18,              // fld target.z
            0xD8,0x64,0x24,0x70,0xD9,0x58,0x08,
            0x5D,0x5B                        // pop ebp; pop ebx
        };
        constexpr std::size_t originalSize = sizeof(kExpectedOffRoadTargetInterfaces);
        constexpr std::size_t nullOffset = 8 + originalSize + 5;
        constexpr std::size_t stubSize = nullOffset + sizeof(nullTarget) + 5;
        auto* stub = static_cast<std::uint8_t*>(VirtualAlloc(
            nullptr, stubSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        if (!stub) return false;
        stub[0] = 0x85; stub[1] = 0xED; // test ebp,ebp
        stub[2] = 0x0F; stub[3] = 0x84; // jz nullTarget
        const auto toNull = static_cast<std::int32_t>(nullOffset - 8);
        std::memcpy(stub + 4, &toNull, sizeof(toNull));
        std::memcpy(stub + 8, kExpectedOffRoadTargetInterfaces, originalSize);
        cpa::CodePatcher::WriteRelativeJump(stub + 8 + originalSize,
            reinterpret_cast<void*>(Rebase(game::address::callsite::OffRoadTargetContinuation)));
        std::memcpy(stub + nullOffset, nullTarget, sizeof(nullTarget));
        cpa::CodePatcher::WriteRelativeJump(stub + nullOffset + sizeof(nullTarget), fallback);
        FlushInstructionCache(GetCurrentProcess(), stub, stubSize);

        std::uint8_t replacement[5] = {0xE9, 0, 0, 0, 0};
        const auto toStub = static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(stub) -
            reinterpret_cast<std::intptr_t>(code + 5));
        std::memcpy(replacement + 1, &toStub, sizeof(toStub));
        if (!cpa::CodePatcher::Patch(site, kExpectedOffRoadTargetInterfaces,
                replacement, sizeof(replacement), false)) {
            VirtualFree(stub, 0, MEM_RELEASE);
            DebugWrite("failed to install off-road null perpetrator guard");
            return false;
        }
        m_hooks.m_pOffRoadPerpetratorGuard = stub;
        DebugWrite("off-road pursuit null perpetrator direction fallback installed");
        return true;
    }

    bool InstallRacerDriveTaskArrestHook() {
        if (m_hooks.m_bRacerDriveTaskArrestInstalled) return true;
        const auto original = Rebase(game::address::function::RacerDriveTaskUpdate);
        const auto* code = reinterpret_cast<const std::uint8_t*>(original);
        if (!cpa::GameMemory::IsExecutableAddress(code) ||
            !IsReadable(code, sizeof(kExpectedRacerDriveTaskUpdatePrologue)) ||
            std::memcmp(code, kExpectedRacerDriveTaskUpdatePrologue,
                sizeof(kExpectedRacerDriveTaskUpdatePrologue)) != 0) {
            DebugWrite("unsupported racer driving task; physics arrest hook disabled");
            return false;
        }
        const auto replacement = reinterpret_cast<std::uintptr_t>(&HookRacerDriveTaskUpdate);
        if (!cpa::CodePatcher::Patch(game::address::callsite::RacerDriveTaskUpdateSlot,
                reinterpret_cast<const std::uint8_t*>(&original),
                reinterpret_cast<const std::uint8_t*>(&replacement),
                sizeof(replacement), false)) {
            DebugWrite("racer driving task vtable mismatch; physics arrest hook disabled");
            return false;
        }
        m_hooks.m_bRacerDriveTaskArrestInstalled = true;
        DebugWrite("FREE ROAM arrested racer driving task override installed");
        return true;
    }

    static void CPA_THISCALL HookVehicleForceStopOff(
        void* vehicle, std::uint32_t flags) {
        auto& self = Instance();
        for (int i = 0; i < self.m_pursuit.TargetCount(); ++i) {
            const auto& target = self.m_pursuit.GetTargets()[i];
            if (target.vehicle == vehicle && target.arrestedInFreeRoam &&
                self.IsCurrentWorldTarget(target, false)) {
                // Native AI cleanup may release the stop on every update.
                // Preserve arrest bits, but allow other stop owners to release theirs.
                flags &= ~game::vehicle_stop::ArrestedFreeRoam;
                break;
            }
        }
        self.m_hooks.m_pVehicleForceStopOff(vehicle, flags);
    }

    bool InstallVehicleForceStopOffHook() {
        if (m_hooks.m_pVehicleForceStopOff) return true;
        constexpr auto address = game::address::function::VehicleForceStopOff;
        constexpr auto size = sizeof(kExpectedVehicleForceStopOffPrologue);
        auto* target = reinterpret_cast<std::uint8_t*>(Rebase(address));
        if (!cpa::GameMemory::IsExecutableAddress(target) ||
            !IsReadable(target, size) ||
            std::memcmp(target, kExpectedVehicleForceStopOffPrologue, size) != 0) {
            DebugWrite("unsupported ForceStopOff signature; arrest stop guard disabled");
            return false;
        }
        auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
            nullptr, size + 5, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        if (!trampoline) return false;
        // Two whole MOV instructions, with no relative operands.
        std::memcpy(trampoline, target, size);
        cpa::CodePatcher::WriteRelativeJump(trampoline + size, target + size);
        FlushInstructionCache(GetCurrentProcess(), trampoline, size + 5);
        std::uint8_t replacement[size];
        std::memset(replacement, 0x90, size);
        replacement[0] = 0xE9;
        const auto displacement = static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(&HookVehicleForceStopOff) -
            reinterpret_cast<std::intptr_t>(target + 5));
        std::memcpy(replacement + 1, &displacement, sizeof(displacement));
        m_hooks.m_pVehicleForceStopOff =
            reinterpret_cast<cpa::hooks::VehicleForceStopOffFn>(trampoline);
        if (!cpa::CodePatcher::Patch(address,
                kExpectedVehicleForceStopOffPrologue, replacement, size, false)) {
            m_hooks.m_pVehicleForceStopOff = nullptr;
            VirtualFree(trampoline, 0, MEM_RELEASE);
            DebugWrite("failed to install arrest stop guard");
            return false;
        }
        DebugWrite("FREE ROAM arrest ForceStopOff guard installed");
        return true;
    }

    void ResetBustedAiStopState() {
        m_pursuit.GetArrest().m_pTarget = nullptr;
        m_pursuit.GetArrest().m_nTargetWorldGeneration = 0;
        m_pursuit.GetArrest().m_dwNextStopGoal = 0;
        m_pursuit.GetArrest().m_bStopGoalAssigned = false;
    }

    void EnforceFreeRoamArrests(DWORD now) {
        for (int index = 0;
             index < m_pursuit.TargetCount();
             ++index) {
            auto& target =
                m_pursuit.GetTargets()[index];
            if (!target.arrestedInFreeRoam ||
                target.despawnRequested ||
                target.source !=
                    EPursuitTargetSource::FreeRoam ||
                !IsCurrentWorldTarget(target, false) ||
                static_cast<LONG>(
                    target.nextArrestStopEnforcement - now) > 0) {
                continue;
            }

            target.nextArrestStopEnforcement =
                now + kBustedVehicleForceStopRefreshMs;
            if (static_cast<DWORD>(now - target.arrestedAt) >= 60000u &&
                CRaceStatus::Get().IsFreeroam()) {
                target.despawnRequested = true;
                if (CSimable(target.simable).RequestDespawn()) {
                    DebugWrite("FREE ROAM arrested racer queued for native despawn after 60 seconds");
                    continue;
                }
                target.despawnRequested = false;
            }
            if (!CIVehicle(target.vehicle).ForceStopOn(
                    game::vehicle_stop::ArrestedFreeRoam)) {
                continue;
            }
            if (!target.arrestStopApplied) {
                char line[192]{};
                wsprintfA(
                    line,
                    "native IVehicle::ForceStopOn(ForceStop|InstantStop) "
                    "latched for "
                    "FREE ROAM arrest: target=%p vehicle=%p "
                    "world=%lu",
                    target.simable,
                    target.vehicle,
                    static_cast<unsigned long>(
                        target.worldGeneration));
                DebugWrite(line);
            }
            target.arrestStopApplied = true;
        }
    }

    float ArrestRewardHeat(const PursuitTargetContext& target) {
        const float heat = cpa::nfs::CPerpetrator::Find(CIVehicle(target.vehicle)).GetHeat();
        if (cpa::nfs::IsCompletedPursuit(PursuitApi::Status(target.pursuit),
                PursuitApi::IsPerpBusted(target.pursuit)) && target.lastPursuitHeat >= 1.0f)
            return target.lastPursuitHeat;
        return std::isfinite(heat) && heat >= 1.0f ? heat :
            target.lastPursuitHeat >= 1.0f ? target.lastPursuitHeat : 1.0f;
    }

    void RecordPlayerArrest(const PursuitTargetContext& target, float heat) {
        char name[192]{};
        const char* displayName = VehicleApi::DisplayName(target.vehicle);
        lstrcpynA(name, displayName && *displayName ? displayName : "RACER", sizeof(name));
        const auto awarded = cpa::nfs::CPoliceGarage::RecordCurrentVehicleArrest(heat);
        m_hud.QueueArrestExperience(name, awarded);
    }

    void FormatPoliceTargetLabel(const PursuitTargetContext& target, char* text, std::size_t size) {
        const char* name = VehicleApi::DisplayName(target.vehicle);
        if (!name || !*name) name = "RACER";
        if (!m_policeCareerMenu.HasActivePoliceCareer()) {
            lstrcpynA(text, name, static_cast<int>(size));
            return;
        }
        const auto experience = m_policeCareerProfile.State().nExperience;
        const auto reward = cpa::PoliceCareerProgression::ArrestExperience(ArrestRewardHeat(target));
        const auto available = cpa::PoliceCareerProgression::AddExperience(experience, reward) - experience;
        std::snprintf(text, size, "%s  +%lu XP", name, static_cast<unsigned long>(available));
    }

    void UpdateBustedAiRacerControl(DWORD now) {
        void* pursuit =
            m_pursuit.GetSession().activePursuit;
        const bool busted =
            m_pursuit.GetSession().IsActive() &&
            PursuitApi::IsSupported(pursuit) &&
            (PursuitApi::IsPerpBusted(pursuit) ||
             PursuitApi::Status(pursuit) ==
                 PursuitStatus::Busted);
        if (!busted) {
            ResetBustedAiStopState();
            EnforceFreeRoamArrests(now);
            return;
        }

        m_world.m_dwSuppressLostVisualUntil =
            now + kLostVisualHandoffSuppressionMs;

        auto* target = FindPursuitTarget(
            m_pursuit.GetSession().activeTarget);
        if (!target ||
            target->worldGeneration !=
                m_pursuit.GetSession().activeWorldGeneration ||
            !IsCurrentWorldTarget(*target)) {
            DebugWrite(
                "busted target ignored: no longer belongs to current world");
            ResetBustedAiStopState();
            EnforceFreeRoamArrests(now);
            return;
        }
        if (m_pursuit.GetArrest().m_pTarget != target->simable ||
            m_pursuit.GetArrest().m_nTargetWorldGeneration !=
                target->worldGeneration) {
            ResetBustedAiStopState();
            m_pursuit.GetArrest().m_pTarget = target->simable;
            m_pursuit.GetArrest().m_nTargetWorldGeneration =
                target->worldGeneration;
        }
        const float arrestHeat = ArrestRewardHeat(*target);
        const bool raceArrest =
            target->source == EPursuitTargetSource::Race &&
            PoliceArrestRaceActive() &&
            RaceParameters() != nullptr;
        if (!raceArrest) {
            if (target->source !=
                EPursuitTargetSource::FreeRoam) {
                CIVehicle(target->vehicle).ForceStopOn();
                return;
            }
            const bool firstLatch =
                !target->arrestedInFreeRoam;
            target->arrestedInFreeRoam = true;
            target->actionableViolation = false;
            if (firstLatch) {
                RecordPlayerArrest(*target, arrestHeat);
                target->arrestedAt = now;
                target->despawnRequested = false;
                target->arrestStopApplied = false;
                target->arrestPhysicsApplied = false;
                target->nextArrestStopEnforcement = 0;
            }
            EnforceFreeRoamArrests(now);
            // The stopped offender can outlive its native pursuit task. Release
            // PlayerCar only after latching the arrest; waiting for EndPursuit
            // leaves detection blocked by an otherwise valid terminal task.
            SynchronizePoliceRadioContext();
            DetachPlayerFromPursuit();
            InterlockedExchangePointer(&m_pursuit.PendingVehicle(), nullptr);
            m_pursuit.FocusTarget() = nullptr;
            m_pursuit.GetDetection() = {};
            m_pursuit.GetDetection().m_bPursuitKeyWasDown =
                (GetAsyncKeyState(m_config.m_nPursuitKey) & 0x8000) != 0;
            m_pursuitContinuation.Reset();
            ResetPoliceBackupObservation();
            ResetBustedAiStopState();
            m_player.GetPursuitAI().StartPatrol();
            DebugWrite("FREE ROAM arrest completed; player returned to patrol");
            return;
        }

        if (static_cast<LONG>(
                m_pursuit.GetArrest().m_dwNextStopGoal - now) > 0) {
            EnforceFreeRoamArrests(now);
            return;
        }
        if (m_pursuit.GetArrest().m_bStopGoalAssigned) return;
        m_pursuit.GetArrest().m_dwNextStopGoal =
            now + kBustedVehicleForceStopRefreshMs;

        const CIVehicle racerVehicle(
            target->vehicle);
        if (racerVehicle.CommitRacerBust()) {
            const bool recorded =
                m_race.AddArrestedOpponent(
                    RaceParameters(),
                    target->simable);
            if (recorded) RecordPlayerArrest(*target, arrestHeat);
            char line[256]{};
            wsprintfA(
                line,
                "native racer arrest committed through "
                "IRacerBustState: target=%p vehicle=%p "
                "raceRecorded=%ld arrested=%ld",
                target->simable, target->vehicle,
                recorded ? 1L : 0L,
                m_race.GetArrestedOpponentCount());
            DebugWrite(line);
            m_pursuit.GetArrest().m_bStopGoalAssigned = true;
            return;
        }

        // Compatibility fallback for race vehicles without IRacerBustState.
        // This is the same IVehicle call used by the native busted-racer path;
        // AIGoalStopShort belongs to the police cleanup branch instead.
        if (!racerVehicle.ForceStopOn()) {
            return;
        }
        if (!m_pursuit.GetArrest().m_bStopGoalAssigned) {
            const bool recorded =
                m_race.AddArrestedOpponent(
                    RaceParameters(), target->simable);
            if (recorded) RecordPlayerArrest(*target, arrestHeat);
            char line[192]{};
            wsprintfA(
                line,
                "native IVehicle::ForceStopOn used for race arrest "
                "fallback: target=%p vehicle=%p raceRecorded=%ld",
                target->simable, target->vehicle,
                recorded ? 1L : 0L);
            DebugWrite(line);
            m_pursuit.GetArrest().m_bStopGoalAssigned = true;
        }
    }

    void FinalizePoliceRace(
        void* playerSimable, bool victory) {
        if (!IsReadable(playerSimable) ||
            !CRaceStatus::Get().FindRacer(playerSimable).IsValid() ||
            m_race.GetRuntime().m_bResolutionInProgress ||
            !m_race.GetRules().IsRunning()) {
            return;
        }

        if (victory) {
            m_pursuitContinuation.Reset();
        } else {
            SuspendPoliceRacePursuit(
                EPolicePursuitTransitionReason::
                    RaceCompleted,
                GetTickCount());
        }
        m_lifecycle.SetRaceActive(false);
        m_lifecycle.Suspend();
        StopPolicePursuitMusic(true);
        if (m_pursuit.GetSession().IsActive() ||
            m_pursuit.GetSession().IsJoining() ||
            PursuitApi::IsSupported(
                m_pursuit.NativePursuit())) {
            DetachPlayerFromPursuit();
        }
        m_pursuit.GetRadio().Clear();
        m_pursuit.GetBullhorn().Clear();
        UpdatePlayerPoliceLights(
            m_player.GetLights().m_pVehicle, false);

        m_race.GetRuntime().m_bResolutionInProgress = true;

        // Publish arrested opponents into GRaceStatus without re-entering the
        // finish-line function with a Simable already transitioned by
        // CommitRacerBust. The latter queues an invalid asynchronous frontend
        // operation and crashes after this function returns.
        int publishedArrests = 0;
        int publishedFinishers = 0;
        const CRaceStatus raceStatus =
            CRaceStatus::Get();
        for (int index = 0;
             index < m_race.GetArrestedOpponentCount();
             ++index) {
            void* arrested =
                m_race.GetArrestedOpponent(index);
            const auto racer =
                raceStatus.FindRacer(arrested);
            if (racer.PublishBustedDidNotFinish()) {
                ++publishedArrests;
            }
        }
        for (int index = 0;
             index < m_race.GetFinishedOpponentCount();
             ++index) {
            void* finisher =
                m_race.GetFinishedOpponent(index);
            const auto racer =
                raceStatus.FindRacer(finisher);
            if (racer.PublishFinished()) {
                ++publishedFinishers;
            }
        }
        // The finish-line notifier recalculates placement from track progress
        // and emits the ordinary race script event. Police results are owned
        // by arrests, so publish the result before emitting any frontend event.
        const bool playerPublished =
            raceStatus.PublishPoliceResult(playerSimable, victory);
        const bool raceClosed =
            playerPublished && raceStatus.SetActivelyRacing(false);
        if (!raceClosed) {
            m_race.GetRuntime().m_bResolutionInProgress = false;
            DebugWrite("police result publication failed; completion deferred");
            return;
        }
        // The native finish script first publishes the transient placement
        // message. Its HUD action later constructs EShowResults, but a police
        // objective has no player finish-line action to perform that second
        // step. Queue it for the end of this HUD tick, after the final access
        // to the outgoing HUD object.
        const bool raceOverMessageQueued =
            victory && raceStatus.ShowRaceOverMessage();

        PoliceCampaignResult campaignResult{};
        if (m_policeCareerMenu.HasActivePoliceCareer()) {
            const int arrestedCount =
                m_race.GetRules().ArrestedCount();
            const int escapedCount =
                m_race.GetFinishedOpponentCount();
            campaignResult =
                m_policeCareerProfile.RecordRaceResult(
                    victory,
                    static_cast<std::uint8_t>(std::min(
                        std::max(arrestedCount, 0), 255)),
                    static_cast<std::uint8_t>(std::min(
                        std::max(escapedCount, 0), 255)),
                    victory ? raceStatus.GetCareerCashReward() : 0u);
            if (campaignResult.bChanged) {
                char campaignLine[320]{};
                wsprintfA(
                    campaignLine,
                    "Police Career result committed: victory=%ld "
                    "case=%u operation=%u regular=%ld warrant=%ld "
                    "caseClosed=%ld campaignComplete=%ld "
                    "experienceAwarded=%lu nextCaseBin=%u",
                    victory ? 1L : 0L,
                    static_cast<unsigned>(campaignResult.nCaseIndex),
                    static_cast<unsigned>(campaignResult.nOperationIndex),
                    campaignResult.bRegularOperationCompleted ? 1L : 0L,
                    campaignResult.bWarrantCompleted ? 1L : 0L,
                    campaignResult.bCaseClosed ? 1L : 0L,
                    campaignResult.bCampaignCompleted ? 1L : 0L,
                    static_cast<unsigned long>(
                        campaignResult.nAwardedExperience),
                    static_cast<unsigned>(
                        campaignResult.nNewCurrentBin));
                DebugWrite(campaignLine);
            }
        }
        m_world.m_bRaceDefeatMessagePending = !victory;
        m_world.m_bRaceDefeatMessageShown = false;
        m_world.m_dwRaceDefeatMessageAt = 0;
        m_world.m_bPostRaceResultsPending = true;
        m_race.GetRuntime().m_bResolutionInProgress = false;
        m_race.GetRules().MarkFinalized();

        // The frontend consumes the summary asynchronously. Preserve the
        // event-scoped finish roster until GRaceStatus leaves this world;
        // otherwise the finished racers become valid pursuit targets again
        // during the transition.
        char line[352]{};
        wsprintfA(
            line,
            "police %s objective handed to native race finish: "
            "player=%p raceOverMessage=%ld "
            "playerPublished=%ld raceClosed=%ld "
            "publishedArrests=%ld publishedFinishers=%ld "
            "arrested=%ld/%ld",
            victory ? "victory" : "failure",
            playerSimable,
            raceOverMessageQueued ? 1L : 0L,
            playerPublished ? 1L : 0L,
            raceClosed ? 1L : 0L,
            publishedArrests,
            publishedFinishers,
            m_race.GetRules().ArrestedCount(),
            m_race.GetRules().OpponentCount());
        DebugWrite(line);
    }

    void ShowPendingPostRaceResults(CHudWidgetArray& hud) {
        if (!m_world.m_bPostRaceResultsPending) {
            return;
        }

        if (m_world.m_bRaceDefeatMessagePending) {
            m_world.m_bRaceDefeatMessagePending = false;
            m_world.m_bRaceDefeatMessageShown =
                hud.GetGenericMessage().RequestPoliceRaceDefeat();
            m_world.m_dwRaceDefeatMessageAt = GetTickCount();
            if (!m_world.m_bRaceDefeatMessageShown) {
                DebugWrite("police defeat HUD message unavailable; opening results");
            }
        }
        if (m_world.m_bRaceDefeatMessageShown &&
            static_cast<DWORD>(GetTickCount() - m_world.m_dwRaceDefeatMessageAt) < 3000u) {
            return;
        }
        m_world.m_bRaceDefeatMessageShown = false;

        // Clear first: EShowResults changes the frontend package immediately
        // and may prevent this HUD widget from receiving another tick.
        m_world.m_bPostRaceResultsPending = false;
        const bool shown =
            CRaceStatus::Get().ShowPostRaceResults();
        DebugWrite(
            shown
                ? "native PostRace_Results frontend opened"
                : "failed to construct native EShowResults event");
    }

    void ResolveLastKnockoutRacer(void* playerSimable) {
        const auto race = CRaceStatus::Get();
        if (!race.IsRaceTimerRunning() ||
            !race.FindRacer(playerSimable).IsValid()) return;

        void* survivor = nullptr;
        bool hasKnockedOutOpponent = false;
        for (int index = 0; index < race.GetRacerCount(); ++index) {
            const auto racer = race.GetRacer(index);
            if (!racer.IsValid()) return;
            void* simable = racer.GetSimable();
            if (simable == playerSimable) continue;
            // Use actual knockout flags, not a guessed/custom race-type enum.
            // A race with only one opponent must not finish at its start.
            hasKnockedOutOpponent |= racer.IsKnockedOut();
            if (racer.IsEliminated() ||
                IsResolvedRaceOpponent(simable)) continue;
            if (!simable || survivor) return;
            survivor = simable;
        }
        if (!hasKnockedOutOpponent || !survivor) return;

        // PlayerCar remains immune to knockout, but is not a racing opponent.
        // Publish through the police finish adapter: the original script
        // would still count PlayerCar and wait for another elimination.
        OnNotifyRaceFinished(survivor);
    }

    bool UpdatePoliceRaceObjective(
        void* playerVehicle,
        void* playerSimable,
        DWORD now) {
        // Observe the edge even while joining/active or paused: holding H
        // must not start another pursuit when the current target disappears.
        const bool keyDown =
            (GetAsyncKeyState(m_config.m_nPursuitKey) & 0x8000) != 0;
        const bool keyPressed = keyDown &&
            !m_pursuit.GetDetection().m_bPursuitKeyWasDown;
        m_pursuit.GetDetection().m_bPursuitKeyWasDown = keyDown;
        const bool raceActive =
            PoliceArrestRaceActive();
        const int nativeRaceMode =
            raceActive ? CurrentRaceType() : -1;
        const int raceMode =
            raceActive
                ? (nativeRaceMode >= 0
                       ? nativeRaceMode
                       : static_cast<int>(
                             PoliceRaceMode::NativeOther))
                : -1;
        if (raceActive) {
            ResolveLastKnockoutRacer(playerSimable);
        }
        const PoliceRaceRoster roster =
            ReadPoliceRaceRoster(playerSimable);

        // Clear a failed join after its feedback interval; retrying still
        // requires a fresh key press, just like the initial pursuit.
        bool joinRetryBlocked = false;
        if (m_pursuit.GetSession().HasJoinFailed()) {
            joinRetryBlocked = static_cast<LONG>(
                    m_pursuit.JoinFailureUntil() - now) > 0;
            if (!joinRetryBlocked) {
                m_pursuit.GetSession().Reset();
                m_pursuit.JoinFailureUntil() = 0;
            }
        }

        void* pursuitTarget =
            m_pursuit.GetSession().activeTarget;
        if (IsResolvedRaceOpponent(
                pursuitTarget)) {
            // A finish notification is authoritative even when
            // GRacerInfo::mFinishedRacing is published later in the frame.
            // End only this unit's pursuit; the police race remains active
            // and will select another unresolved opponent.
            InterlockedExchangePointer(
                &m_pursuit.PendingVehicle(), nullptr);
            m_pursuit.RequestInFlightVehicle() =
                nullptr;
            DetachPlayerFromPursuit();
            ResetBustedAiStopState();
            m_pursuit.FocusTarget() = nullptr;
            m_pursuit.NextRetargetTime() = 0;
            m_race.GetRuntime().m_dwNextPursuit =
                now + m_config.m_dwPursuitRequestCooldown;
            DebugWrite(
                "finished racer detached from police pursuit; "
                "race objective continues");
        }

        void* pursuit =
            m_pursuit.GetSession().activePursuit;
        PoliceRacePursuitState pursuitState =
            PoliceRacePursuitState::None;
        if (m_pursuit.GetSession().IsActive() &&
            PursuitApi::IsSupported(pursuit)) {
            pursuitState =
                m_race.ClassifyPursuit(pursuit);
        }

        const auto update = m_race.GetRules().Synchronize(
            RaceParameters(), raceMode, raceActive,
            roster, pursuitState, now);
        if (update.started) {
            m_race.GetRuntime().m_bFinishSuppressionLogged = false;
            m_race.GetRuntime().m_dwNextPursuit = now;
            char line[160]{};
            wsprintfA(
                line,
                "police race objective active: mode=%ld arrest all %ld racers",
                raceMode, roster.opponents);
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
        if (update.finalizeVictory ||
            update.finalizeFailure) {
            FinalizePoliceRace(
                playerSimable,
                update.finalizeVictory);
            return true;
        }
        if (IsGameAudioPaused() || joinRetryBlocked ||
            !m_race.GetRules().IsRunning() ||
            m_pursuit.GetSession().IsJoining() ||
            m_pursuit.GetSession().IsActive() ||
            PursuitApi::IsSupported(
                m_pursuit.NativePursuit()) ||
            static_cast<LONG>(
                m_race.GetRuntime().m_dwNextPursuit - now) > 0) {
            return false;
        }

        PursuitTargetContext* target =
            FindPursuitTarget(m_pursuit.FocusTarget());
        if (target &&
            !IsSelectablePursuitTarget(
                *target, true)) {
            target = nullptr;
            m_pursuit.FocusTarget() = nullptr;
        }
        if (!target && m_pursuit.TargetCount() > 0) {
            float nearest =
                3.402823466e+38F;
            for (int index = 0;
                 index < m_pursuit.TargetCount();
                 ++index) {
                if (!IsSelectablePursuitTarget(
                        m_pursuit.GetTargets()[index],
                        true)) {
                    continue;
                }
                if (m_pursuit.GetTargets()[index].
                        distanceToPlayerSquared <
                    nearest) {
                    nearest = m_pursuit.GetTargets()[index].
                        distanceToPlayerSquared;
                    target = &m_pursuit.GetTargets()[index];
                }
            }
        }
        if (!target) return false;

        m_pursuit.FocusTarget() = target->simable;
        if (!keyPressed) return false;
        if (!DispatchNativeCopToSpeedingRacer(
                playerVehicle, playerSimable,
                *target)) {
            m_race.GetRuntime().m_dwNextPursuit = now + 250u;
            return false;
        }
        m_race.GetRuntime().m_dwNextPursuit =
            now + m_config.m_dwPursuitRequestCooldown;
        char line[192]{};
        wsprintfA(
            line,
            "police race pursuit dispatched by pursuit key: "
            "target=%p race=%ld unit=%p",
            target->simable, target->raceIndex + 1,
            playerVehicle);
        DebugWrite(line);
        return false;
    }

    void UpdatePlayerPoliceLights(
        void* playerVehicle, bool active) {
        if (m_player.GetLights().m_pVehicle != playerVehicle) {
            if (IsReadable(m_player.GetLights().m_pVehicle)) {
                CIVehicle(
                    m_player.GetLights().m_pVehicle).
                    SetPoliceLights(false);
            }
            m_player.GetLights().m_pVehicle =
                IsReadable(playerVehicle) ? playerVehicle : nullptr;
            m_player.GetLights().m_nActiveChannels = 0u;
        }
        const std::uint32_t desiredChannels = active
            ? game::vehicle_light::PoliceAll
            : 0u;
        if (!m_player.GetLights().m_pVehicle ||
            m_player.GetLights().m_nActiveChannels == desiredChannels) {
            return;
        }
        auto vehicle = CIVehicle(m_player.GetLights().m_pVehicle);
        const std::uint32_t disabledChannels =
            m_player.GetLights().m_nActiveChannels & ~desiredChannels;
        const std::uint32_t enabledChannels =
            desiredChannels & ~m_player.GetLights().m_nActiveChannels;
        bool updated = true;
        if (disabledChannels != 0u) {
            updated = vehicle.SetPoliceLightChannels(
                disabledChannels, false) && updated;
        }
        if (enabledChannels != 0u) {
            updated = vehicle.SetPoliceLightChannels(
                enabledChannels, true) && updated;
        }
        if (!updated) return;
        m_player.GetLights().m_nActiveChannels = desiredChannels;
        DebugWrite(
            active
                ? "native PlayerCar police-light channels enabled"
                : "native PlayerCar police-light channels disabled");
    }

    bool PlayerPursuitPresentationActive() {
        if (!PoliceRuntimeHooksActive() ||
            !m_pursuit.GetSession().IsActive() ||
            !m_player.GetPursuitAI().inPursuit) {
            return false;
        }

        void* pursuit = m_pursuit.GetSession().activePursuit;
        if (!PursuitApi::IsSupported(pursuit) ||
            PursuitApi::IsPerpBusted(pursuit)) {
            return false;
        }

        return !cpa::nfs::IsTerminalPursuitStatus(
            PursuitApi::Status(pursuit));
    }

    bool PolicePlayerEmergencyEquipmentActive() {
        return PlayerPursuitPresentationActive() ||
            m_pursuitContinuation.IsJoinPending() ||
            (m_pursuit.GetTargetSelector().
                 IsInProgress() &&
             m_pursuit.GetSession().IsJoining());
    }

    void UpdateController() {
        m_freeroamRacers.Update(
            CSimable(PlayerSimable()).GetVehicle(),
            m_config.m_bEnabled, IsGameAudioPaused(), GetTickCount());
        const SPolicePlayerFrameContext frame =
            CapturePolicePlayerFrame();
        void* playerVehicle = frame.m_pVehicle;
        void* playerSimable = frame.m_pSimable;
        const bool policeMode =
            frame.m_bPoliceVehicle;
        const bool drivingSessionActive =
            m_lifecycle.ShouldRun(frame);
        if (!drivingSessionActive) {
            const bool heldPoliceRole =
                m_lifecycle.HoldsPoliceRole();
            if (m_lifecycle.WasRaceActive()) {
                if (!m_pursuitContinuation.IsPending() &&
                    (m_pursuit.GetSession().IsActive() ||
                     m_pursuit.GetSession().IsJoining())) {
                    SuspendPoliceRacePursuit(
                        EPolicePursuitTransitionReason::
                            RaceExited,
                        GetTickCount());
                } else if (
                    !m_pursuitContinuation.IsPending()) {
                    m_pursuitContinuation.Reset();
                }
                m_lifecycle.SetRaceActive(false);
            }
            m_lifecycle.Suspend();
            // This flag is consumed by AICopManager and SoundAI hooks that can
            // run at other points in the same frame. Drop it before touching
            // native activity state so neither hook can resurrect the outgoing
            // PlayerCar or pursuit while GRaceStatus is changing worlds.
            InterlockedExchange(&m_world.m_bPoliceRuntimeActive, 0L);
            StopPolicePursuitMusic(
                frame.m_bLoading || frame.m_bDrivingSessionActive);
            m_pursuit.GetRadio().Clear();
            m_pursuit.GetBullhorn().Clear();
            m_race.Reset();
            // Release only the current player's collision-mask lease.
            RestorePlayerBarrierFilter();
            m_racerHeat.Reset();
            m_pursuit.GetDiagnostics().m_pBullhornFailure = nullptr;
            m_pursuit.GetDiagnostics().m_pRadioPromotedPursuit = nullptr;
            m_pursuit.GetDiagnostics().m_pRadioPromotionFailure = nullptr;
            SynchronizePlayerSoundAiRegistration(
                nullptr, nullptr, false);
            if (heldPoliceRole) {
                UpdatePlayerPoliceLights(
                    m_player.GetLights().m_pVehicle, false);
                SetPolicePlayerMinimapClassification(false);
                DetachPlayerFromPursuit();
                ReleasePolicePlayerRequestState();
                RestorePlayerBarrierFilter();
                m_pursuit.FocusTarget() = nullptr;
                m_pursuit.GetDetection().m_pSpeedingCandidate = nullptr;
                m_pursuit.GetDetection().m_nCandidateWorldGeneration = 0;
                m_pursuit.GetDetection().m_dwCandidateSince = 0;
                m_pursuit.GetDetection().m_dwCandidateLastSeen = 0;
                m_pursuit.GetDetection().m_pAcceptedOffender = nullptr;
                m_pursuit.GetDetection().m_nAcceptedWorldGeneration = 0;
                m_pursuit.GetDetection().m_bPursuitKeyWasDown = false;
                m_pursuit.GetDetection().m_dwNextRequest = 0;
                m_hud.GetState().m_szStatusText[0] = '\0';
                ResetBustedAiStopState();
                InterlockedExchangePointer(
                    &m_pursuit.PendingVehicle(), nullptr);
                m_player.GetPursuitAI().StartPatrol();
                if (m_pursuit.PlayerTarget()) {
                    Clear(m_pursuit.PlayerTarget());
                }
                m_player.GetPursuitAI().pursuitTarget =
                    m_pursuit.PlayerTarget();
                m_player.SetAIObject(nullptr);
                m_player.GetAttachable().Reset();
                m_siren.GetDiagnostics().m_bControllerDumped = false;
                DebugWrite(
                    policeMode
                        ? "police-player runtime detached for world transition"
                        : "police-player mode ended");
            }
            m_lifecycle.Detach();
            return;
        }
        if (m_player.IsBound() &&
            !m_player.IsBoundTo(
                playerSimable, playerVehicle)) {
            InterlockedExchange(&m_world.m_bPoliceRuntimeActive, 0L);
            StopPolicePursuitMusic(true);
            // Keep the old COM identity exposed until both native activities have
            // detached from the outgoing PlayerCar.
            SynchronizePlayerSoundAiRegistration(
                nullptr, nullptr, false);
            m_pursuit.GetRadio().Clear();
            m_pursuit.GetBullhorn().Clear();
            m_pursuit.GetDiagnostics().m_pBullhornFailure = nullptr;
            m_racerHeat.Reset();
            ReleasePolicePlayerRequestState();
            m_player.GetAttachable().Reset();
            m_player.SetAIObject(nullptr);
        }
        void* playerAiComObject =
            IsReadable(playerVehicle, sizeof(void*) * 2)
                ? *reinterpret_cast<void**>(
                      static_cast<std::uint8_t*>(playerVehicle) +
                      sizeof(void*))
                : nullptr;
        m_player.SetAIObject(
            IsReadable(playerAiComObject)
                ? playerAiComObject
                : nullptr);
        if (!ValidatePolicePlayerOwnership(
                playerVehicle)) {
            InterlockedExchange(
                &m_world.m_bPoliceRuntimeActive,
                0L);
            m_lifecycle.Suspend();
            StopPolicePursuitMusic();
            SynchronizePlayerSoundAiRegistration(
                nullptr, nullptr, false);
            UpdatePlayerPoliceLights(
                m_player.GetLights().m_pVehicle,
                false);
            return;
        }
        const bool policeArrestRace =
            PoliceArrestRaceActive();
        const bool raceFeatures =
            PoliceRaceFeaturesEnabled() ||
            policeArrestRace;
        if (m_lifecycle.WasRaceActive() &&
            !policeArrestRace) {
            const bool suspended =
                SuspendPoliceRacePursuit(
                    EPolicePursuitTransitionReason::
                        RaceExited,
                    GetTickCount());
            if (suspended) {
                StopPolicePursuitMusic(true);
                m_pursuit.GetRadio().Clear();
                m_pursuit.GetBullhorn().Clear();
                DetachPlayerFromPursuit();
                UpdatePlayerPoliceLights(
                    m_player.GetLights().m_pVehicle,
                    false);
            }
            m_lifecycle.Suspend();
        }
        const bool firstBinding =
            m_lifecycle.BeginBinding(
                playerSimable,
                playerVehicle);
        if (firstBinding) {
            m_racerHeat.Reset();
            m_pursuit.ResetTargets();
            m_pursuit.NextRetargetTime() = 0;
            m_hud.GetState().m_szStatusText[0] = '\0';
            m_hud.GetState().m_dwNextTelemetry = 0;
            m_hud.GetState().m_pLastDebugTarget = nullptr;
            m_pursuit.GetDetection().m_pSpeedingCandidate = nullptr;
            m_pursuit.GetDetection().m_nCandidateWorldGeneration = 0;
            m_pursuit.GetDetection().m_dwCandidateSince = 0;
            m_pursuit.GetDetection().m_dwCandidateLastSeen = 0;
            m_pursuit.GetDetection().m_pAcceptedOffender = nullptr;
            m_pursuit.GetDetection().m_nAcceptedWorldGeneration = 0;
            m_pursuit.GetDetection().m_bPursuitKeyWasDown = false;
            m_pursuit.GetDetection().m_dwNextRequest = 0;
            InterlockedExchangePointer(
                &m_pursuit.PendingVehicle(), nullptr);
            SetPolicePlayerMinimapClassification(true);
            if (CRaceStatus::Get().IsFreeroam() &&
                m_pursuitContinuation.IsSuspended()) {
                m_pursuitContinuation.BeginResolve(
                    m_lifecycle.GetWorldGeneration(),
                    GetTickCount());
            }
            DebugWrite("police-player mode active");
        }
        // Collision filtering is a police-player capability in every race.
        // Rework's pursuit-race switch controls race features, not barriers.
        if (RaceIsActive()) {
            ApplyPlayerBarrierFilter();
        } else {
            RestorePlayerBarrierFilter();
        }
        m_lifecycle.EnterPatrol();
        m_lifecycle.SetRaceActive(policeArrestRace);
        InterlockedExchange(
            &m_world.m_bTransitionCleanupComplete, 0L);
        InterlockedExchange(&m_world.m_bPoliceRuntimeActive, 1L);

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
                m_pursuit.NextRetargetTime() - now) <= 0;
        if (refreshDue) {
            m_pursuit.NextRetargetTime() =
                now + m_config.m_dwRetargetInterval;
            if (raceFeatures) {
                RefreshPursuitTargets(
                    playerVehicle, playerSimable);
            } else {
                RefreshFreeRoamTargets(
                    playerVehicle, playerSimable);
            }
            SynchronizeRacerHeat();
        }

        const bool continuingPursuit =
            !policeArrestRace &&
            UpdateContinuedPursuit(
                playerVehicle,
                playerSimable,
                now);
        UpdatePursuitTargetSelection(
            playerVehicle,
            playerSimable,
            policeArrestRace,
            now);
        UpdateBustedAiRacerControl(now);
        if (policeArrestRace) {
            ObservePoliceRacePursuitContinuation();
            const bool raceFinalized =
                UpdatePoliceRaceObjective(
                    playerVehicle, playerSimable, now);
            m_pursuit.GetDetection().m_pSpeedingCandidate = nullptr;
            m_pursuit.GetDetection().m_nCandidateWorldGeneration = 0;
            m_pursuit.GetDetection().m_dwCandidateSince = 0;
            m_pursuit.GetDetection().m_dwCandidateLastSeen = 0;
            m_pursuit.GetDetection().m_pAcceptedOffender = nullptr;
            m_pursuit.GetDetection().m_nAcceptedWorldGeneration = 0;
            if (raceFinalized) {
                InterlockedExchange(
                    &m_world.m_bPoliceRuntimeActive, 0L);
                return;
            }
        } else {
            if (m_race.GetRules().IsActive()) {
                m_race.Reset();
            }
            if (!continuingPursuit) {
                UpdateSpeedingRacerDetection(
                    playerVehicle, playerSimable, now);
            }
        }
        UpdatePlayerPoliceLights(
            playerVehicle,
            PolicePlayerEmergencyEquipmentActive());
        if (refreshDue) {
            void* racer = raceFeatures
                ? SelectStableRacer(playerVehicle)
                : m_pursuit.FocusTarget();
            RetargetAllCops(playerVehicle, playerSimable, racer);
            SynchronizePolicePlayerPursuit(
                playerVehicle, now);
            // AddVehicle changes the target's native contingent immediately.
            RefreshNativePursuitState();
        }
        UpdatePlayerPursuitObservation(
            playerVehicle, now);
        if (refreshDue) {
            LogPlayerPursuitTelemetry(now);
        }
        SynchronizePoliceRadioContext();
        SynchronizePolicePursuitMusic(
            playerVehicle,
            policeArrestRace);
        SynchronizePoliceBullhorn(
            playerVehicle, now);
        SynchronizeSuspectObservations(now);
        if (m_pursuit.GetSession().IsActive() ||
            m_pursuit.GetSession().IsJoining() ||
            m_pursuitContinuation.IsJoinPending()) {
            m_lifecycle.EnterPursuit();
        } else {
            m_lifecycle.EnterPatrol();
        }
    }

    void LogFocusedTarget(const PursuitTargetContext* target) {
        if (!target) {
            m_hud.GetState().m_pLastDebugTarget = nullptr;
            return;
        }
        const char* vehicleName = VehicleApi::Name(target->vehicle);
        if (!vehicleName || !*vehicleName) vehicleName = "RACER";

        if (target->simable != m_hud.GetState().m_pLastDebugTarget) {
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
            m_hud.GetState().m_pLastDebugTarget = target->simable;
        }
    }

    bool BuildPoliceHudPanelText(
        char* text, int textCapacity,
        PursuitTargetContext** displayedTarget) {
        if (!text || textCapacity <= 0) return false;
        text[0] = '\0';
        const bool policeRaceActive =
            m_race.GetRules().IsActive();
        if (m_pursuit.GetSession().IsActive() &&
            !PlayerPursuitPresentationActive() &&
            !policeRaceActive) {
            if (displayedTarget) *displayedTarget = nullptr;
            return false;
        }

        void* targetSimable = nullptr;
        if (m_pursuit.GetSession().IsActive()) {
            targetSimable =
                m_pursuit.GetSession().activeTarget;
        } else if (m_pursuit.GetSession().IsJoining()) {
            targetSimable =
                m_pursuit.GetSession().candidateTarget;
        } else if (
            m_pursuit.GetSession().HasJoinFailed()) {
            targetSimable =
                m_pursuit.GetSession().candidateTarget;
        } else if (m_pursuit.GetDetection().m_pAcceptedOffender) {
            targetSimable = m_pursuit.GetDetection().m_pAcceptedOffender;
        } else if (m_pursuit.GetDetection().m_pSpeedingCandidate) {
            targetSimable = m_pursuit.GetDetection().m_pSpeedingCandidate;
        } else {
            targetSimable = m_pursuit.FocusTarget();
        }

        auto* target = FindPursuitTarget(targetSimable);
        if (displayedTarget) *displayedTarget = target;
        if (!target) {
            if (!policeRaceActive) return false;
            const char* state =
                m_race.GetRules().Outcome() ==
                        PoliceRaceOutcome::VictoryPending
                    ? "ALL TARGETS BUSTED"
                    : m_race.GetRules().Outcome() ==
                              PoliceRaceOutcome::FailurePending
                        ? "TARGET ESCAPED"
                        : "ACQUIRING TARGET";
            wsprintfA(
                text,
                "POLICE RACE %ld/%ld - %s",
                m_race.GetRules().ArrestedCount(),
                m_race.GetRules().OpponentCount(),
                state);
            return true;
        }

        const char* vehicleName = VehicleApi::Name(target->vehicle);
        if (!vehicleName || !*vehicleName) vehicleName = "RACER";

        if (m_pursuit.GetSession().IsJoining()) {
            const bool switchingTarget =
                m_pursuit.GetTargetSelector().
                    IsInProgress();
            if (policeRaceActive) {
                wsprintfA(
                    text,
                    switchingTarget
                        ? "POLICE %ld/%ld - SWITCH %.18s"
                        : "POLICE %ld/%ld - DISPATCH %.18s",
                    m_race.GetRules().ArrestedCount(),
                    m_race.GetRules().OpponentCount(),
                    vehicleName);
            } else {
                wsprintfA(
                    text,
                    switchingTarget
                        ? "SWITCHING TARGET %.24s"
                        : "DISPATCHING TARGET %.24s",
                    vehicleName);
            }
            return true;
        }

        if (m_pursuit.GetSession().HasJoinFailed()) {
            lstrcpynA(
                text, "PURSUIT UNAVAILABLE",
                textCapacity);
            return true;
        }

        if (m_pursuit.GetSession().IsActive()) {
            void* pursuit =
                m_pursuit.GetSession().activePursuit;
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
                        m_race.GetRules().ArrestedCount(),
                        m_race.GetRules().OpponentCount(),
                        vehicleName);
                } else if (cooldown) {
                    wsprintfA(
                        text,
                        "POLICE %ld/%ld - SEARCH %.15s",
                        m_race.GetRules().ArrestedCount(),
                        m_race.GetRules().OpponentCount(),
                        vehicleName);
                } else if (canBust) {
                    wsprintfA(
                        text,
                        "POLICE %ld/%ld - ARREST %ld%% %.10s",
                        m_race.GetRules().ArrestedCount(),
                        m_race.GetRules().OpponentCount(),
                        arrestPercent, vehicleName);
                } else {
                    wsprintfA(
                        text,
                        "POLICE %ld/%ld - PURSUE %.16s",
                        m_race.GetRules().ArrestedCount(),
                        m_race.GetRules().OpponentCount(),
                        vehicleName);
                }
                AppendBackupCountdownToHudText(
                    text, textCapacity,
                    pursuit, GetTickCount());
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
            AppendBackupCountdownToHudText(
                text, textCapacity,
                pursuit, GetTickCount());
            return true;
        }

        const DWORD now = GetTickCount();
        const bool promptConfirmed =
            m_pursuit.GetDetection().m_pAcceptedOffender ||
            (m_pursuit.GetDetection().m_pSpeedingCandidate == target->simable &&
             static_cast<DWORD>(
                 now - m_pursuit.GetDetection().m_dwCandidateSince) >=
                 m_config.m_dwDetectionConfirmation);
        if (promptConfirmed) {
            if (m_pursuit.GetDetection().m_pAcceptedOffender) {
                lstrcpynA(
                    text, "PURSUIT REQUEST ACCEPTED",
                    textCapacity);
            } else {
                // Keep the string stable. Continuously embedding the live speed
                // made the stock message widget restart its transition on almost
                // every frame.
                wsprintfA(
                    text, "SPEEDING %.20s - H: PURSUE",
                    vehicleName);
            }
            return true;
        }

        if (m_config.m_bShowTargetInfo || m_config.m_bDebugTargetOverlay) {
            wsprintfA(
                text, "TARGET %ld: %.24s",
                target->raceIndex + 1, vehicleName);
            return true;
        }
        return false;
    }

    void UpdatePoliceHudPanel(
        CHudWidgetArray& hud) {
        m_hud.HidePursuitRequest();
        const auto& detection = m_pursuit.GetDetection();
        const bool raceRequest = PoliceArrestRaceActive();
        const bool candidateReady = raceRequest
            ? m_pursuit.FocusTarget() != nullptr
            : detection.m_pSpeedingCandidate &&
                static_cast<DWORD>(GetTickCount() - detection.m_dwCandidateSince) >=
                    m_config.m_dwDetectionConfirmation;
        if ((raceRequest || m_config.m_bSpeedDetectionEnabled) &&
            !PursuitApi::IsSupported(m_pursuit.NativePursuit()) &&
            !m_pursuit.GetSession().IsActive() &&
            !m_pursuit.GetSession().IsJoining() &&
            !m_pursuit.GetSession().HasJoinFailed() &&
            !detection.m_pAcceptedOffender &&
            candidateReady) {
            auto* candidate = FindPursuitTarget(raceRequest
                ? m_pursuit.FocusTarget() : detection.m_pSpeedingCandidate);
            if (candidate && !candidate->arrestedInFreeRoam &&
                (raceRequest
                    ? IsSelectablePursuitTarget(*candidate, true)
                    : candidate->worldGeneration == detection.m_nCandidateWorldGeneration) &&
                IsCurrentWorldTarget(*candidate)) {
                m_hud.HideTargetPanel(hud);
                char name[192]{};
                FormatPoliceTargetLabel(*candidate, name, sizeof(name));
                char key[32]{};
                const UINT scan = MapVirtualKeyA(m_config.m_nPursuitKey, MAPVK_VK_TO_VSC);
                if (!GetKeyNameTextA(static_cast<LONG>(scan << 16), key, sizeof(key))) {
                    wsprintfA(key, "VK %02X", m_config.m_nPursuitKey);
                }
                char action[64]{};
                wsprintfA(action, "[%s] START PURSUIT", key);
                m_hud.UpdatePursuitRequest(name, action);
                return;
            }
        }
        // This overlay describes only the committed pursuit assignment.
        // Patrol detections and join candidates must never make it visible.
        if (!PlayerPursuitPresentationActive()) {
            m_hud.HideTargetPanel(hud);
            return;
        }
        auto* target = FindPursuitTarget(m_pursuit.GetSession().activeTarget);
        if (!target || !target->vehicle ||
            !VehicleApi::IsActive(target->vehicle) ||
            VehicleApi::IsDestroyed(target->vehicle)) {
            m_hud.HideTargetPanel(hud);
            return;
        }
        const char* name = VehicleApi::DisplayName(target->vehicle);
        if (!name || !*name) {
            m_hud.HideTargetPanel(hud);
            return;
        }
        LogFocusedTarget(target);
        SPoliceHUDPanelModel model{};
        model.m_bAssignedPursuitTarget = true;
        FormatPoliceTargetLabel(*target, model.m_szTarget, sizeof(model.m_szTarget));
        m_hud.UpdateTargetPanel(hud, model);
    }

    void UpdateNativePolicePursuitBoardModel(
        CHudWidgetArray& hud) {
        if (!PolicePlayerMode(nullptr, nullptr)) return;
        const auto board = hud.GetPursuitBoard();
        void* pursuit =
            m_pursuit.GetSession().activePursuit;
        const bool active =
            PolicePlayerMode(nullptr, nullptr) &&
            PlayerPursuitPresentationActive();
        int unitCount =
            active ? PursuitApi::CopCount(pursuit) : 0;
        if (active && unitCount < 1) unitCount = 1;

        float arrestProgress =
            active ? PursuitApi::ArrestProgress(pursuit) : 0.0f;
        const bool busted =
            active &&
            (PursuitApi::IsPerpBusted(pursuit) ||
             PursuitApi::Status(pursuit) ==
                 PursuitStatus::Busted);
        const CAIPursuit nativePursuit(active ? pursuit : nullptr);
        // Use the same source for the native board, text overlay and diagnostics.
        const float backupSeconds = active
            ? BackupCountdownSeconds(pursuit, GetTickCount())
            : 0.0f;

        // Override the stock model after its dispatcher. Board slot 5 is the
        // native BACKUP setter (0x568CC0); slot 7 is elapsed pursuit time.
        if (!board.SetModel(
                active, arrestProgress,
                busted, backupSeconds,
                unitCount)) {
            return;
        }

        board.SetTargetInSight(active && nativePursuit.IsPerpInSight());
        board.SetElapsedSeconds(active ? nativePursuit.GetElapsedSeconds() : 0.0f);
        board.SetGaugeCurrent(
            active ? nativePursuit.GetCooldownSecondsRemaining() : 0.0f);
        const float cooldownRequired = active
            ? nativePursuit.GetCooldownSecondsRequired() : 1.0f;
        board.SetGaugeMaximum(
            std::isfinite(cooldownRequired) && cooldownRequired > 0.0f
                ? cooldownRequired : 1.0f);

        const float heat = active
            ? cpa::nfs::CPerpetrator::Find(
                  CSimable(nativePursuit.GetTargetSimable()).GetVehicle()).GetHeat()
            : 0.0f;
        hud.SetPursuitHeat(std::isfinite(heat) && heat >= 1.0f ? heat : 0.0f);

        // Pursuit Bounty shows the XP for arresting the focused suspect.
        // Only the first confirmed player arrest commits this reward.
        const bool showExperience = active && m_policeCareerMenu.HasActivePoliceCareer();
        const auto arrestExperience = showExperience
            ? cpa::PoliceCareerProgression::ArrestExperience(heat) : 0u;
        board.SetBounty(arrestExperience);
        if (showExperience) {
            char rewardText[32]{};
            wsprintfA(rewardText, "%lu XP", static_cast<unsigned long>(arrestExperience));
            // Native pursuit-board bounty text (+0x9C), resolved anew each frame.
            cpa::nfs::CFEngPackage("HUD_SingleRace.fng").SetLiteralTextNode(
                0x875E92EBu, rewardText);
        }

        if (active && !m_hud.GetState().m_bPursuitBoardLogged) {
            DebugWrite(
                "native pursuit board bound to focused AI-racer pursuit");
            m_hud.GetState().m_bPursuitBoardLogged = true;
        } else if (!active) {
            m_hud.GetState().m_bPursuitBoardLogged = false;
        }
    }

    void ApplyPursuitHud(
        CHudWidgetArray& hud) {
        if (!PolicePlayerMode(nullptr, nullptr) ||
            !PolicePlayerDrivingSessionActive() ||
            IsGameAudioPaused()) {
            m_hud.HideTargetPanel(hud);
            return;
        }
        m_hud.HidePlayerPursuitMeters(hud);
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
        for (void* candidate : m_siren.GetState().m_pRecentContainers) {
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
        if (IsCarSfxSiren(m_siren.GetState().m_pController) &&
            IsReadable(
                m_siren.GetState().m_pOwner,
                game::CarSfxContainer::MinimumReadableSize) &&
            m_siren.GetState().m_pOwner->State() == audioState) {
            return true;
        }

        auto* cursor = owner->ActiveComponents();
        game::CarSfxComponent* tail = nullptr;
        for (int i = 0; cursor && i < 64; ++i) {
            if (!IsReadable(cursor, sizeof(void*) * 2)) return false;
            if (IsCarSfxSiren(cursor)) {
                m_siren.GetState().m_pController =
                    static_cast<game::CarSfxSiren*>(cursor);
                m_siren.GetState().m_pOwner = owner;
                return true;
            }
            tail = cursor;
            cursor =
                static_cast<game::CarSfxComponent*>(cursor->Next());
        }
        if (cursor) return false;

        auto* context = owner->Context();
        if (!IsReadable(context, 0x10u)) return false;
        auto* assignDefaultMixersTarget =
            reinterpret_cast<std::uint8_t*>(
                Rebase(
                    game::address::function::
                        AssignDefaultCarSfxMixers));
        if (!IsReadable(
                assignDefaultMixersTarget,
                sizeof(kExpectedAssignDefaultCarSfxMixersPrologue)) ||
            std::memcmp(
                assignDefaultMixersTarget,
                kExpectedAssignDefaultCarSfxMixersPrologue,
                sizeof(kExpectedAssignDefaultCarSfxMixersPrologue)) != 0) {
            DebugWrite(
                "unsupported speed.exe: CARSFX fallback mixer mismatch");
            return false;
        }
        auto* createSirenTarget = reinterpret_cast<std::uint8_t*>(
            Rebase(game::address::function::CreateCarSfxSiren));
        if (!IsReadable(
                createSirenTarget,
                sizeof(kExpectedCreateCarSfxSirenPrologue)) ||
            std::memcmp(
                createSirenTarget,
                kExpectedCreateCarSfxSirenPrologue,
                sizeof(kExpectedCreateCarSfxSirenPrologue)) != 0) {
            DebugWrite(
                "unsupported speed.exe: CARSFX_Siren factory mismatch");
            return false;
        }
        const auto createSiren = reinterpret_cast<CreateCarSfxSirenFn>(
            createSirenTarget);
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
        const auto initialize = VirtualFunction<InitializeFn>(
            siren, game::slot::CarSfxInitialize);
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
                assignDefaultMixersTarget);
        assignDefaultMixers(owner);
        if (!IsReadable(
                siren->PrimaryMixer(),
                sizeof(m_siren.GetState().m_primaryMixer)) ||
            !IsReadable(
                siren->ActiveMixer(),
                sizeof(m_siren.GetState().m_activeMixer))) {
            return false;
        }
        std::memcpy(
            &m_siren.GetState().m_primaryMixer, siren->PrimaryMixer(),
            sizeof(m_siren.GetState().m_primaryMixer));
        std::memcpy(
            &m_siren.GetState().m_activeMixer, siren->ActiveMixer(),
            sizeof(m_siren.GetState().m_activeMixer));
        m_siren.GetState().m_nBasePitchCents =
            m_siren.GetState().m_activeMixer.PitchCents();
        m_siren.GetState().m_nPitchCents =
            m_siren.GetState().m_nBasePitchCents;
        // At 100% the native CARSFX event retains its full pre-gain. The
        // stock SFXCTL_MasterVol stage then applies the game's car/SFX volume
        // setting downstream, exactly as it does for the rest of the vehicle.
        m_siren.GetState().m_activeMixer.SetSirenVolumePercent(
            m_config.m_bSirenFollowsGameCarVolume
                ? 100
                : m_config.m_nSirenVolumePercent);
        m_siren.GetState().m_bMixerMuted =
            m_siren.GetState().m_nLiveState == kNativeSirenOff ||
            !PolicePlayerMode(nullptr, nullptr);
        if (m_siren.GetState().m_bMixerMuted) {
            m_siren.GetState().m_activeMixer.SetMuted();
        }
        siren->PrimaryMixer() = &m_siren.GetState().m_primaryMixer;
        siren->ActiveMixer() = &m_siren.GetState().m_activeMixer;
        initialize(siren);

        m_siren.GetState().m_pController = siren;
        m_siren.GetState().m_pOwner = owner;
        if (!m_siren.GetDiagnostics().m_bDeferredCreatedLogged) {
            DebugWrite(
                "player CARSFX_Siren created with native fallback mixers");
            m_siren.GetDiagnostics().m_bDeferredCreatedLogged = true;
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
        auto* siren = m_siren.GetState().m_pController;
        if (!IsReadable(siren, game::CarSfxSiren::Size) ||
            !IsCarSfxSiren(siren) ||
            siren->ActiveMixer() != &m_siren.GetState().m_activeMixer) {
            return;
        }

        // During pause the normal CARSFX frame pass is suspended. Submit one
        // update to the already existing voice so the gain transition is applied
        // immediately. Voice() remains intact, so this cannot create a duplicate.
        using UpdateSoundFn = void(CPA_THISCALL*)(void*);
        const auto updateSound =
            VirtualFunction<UpdateSoundFn>(
                siren, game::slot::CarSfxUpdateSound);
        if (updateSound) updateSound(siren);
    }

    void SetPlayerSirenMixerMuted(bool shouldMute) {
        if (shouldMute == m_siren.GetState().m_bMixerMuted) return;

        if (shouldMute) {
            m_siren.GetState().m_activeMixer.SetMuted();
        } else {
            m_siren.GetState().m_activeMixer.SetSirenVolumePercent(
                m_config.m_bSirenFollowsGameCarVolume
                    ? 100
                    : m_config.m_nSirenVolumePercent);
        }
        m_siren.GetState().m_bMixerMuted = shouldMute;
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
            m_siren.GetState().m_nBasePitchCents, timeScale);
        if (pitchCents == m_siren.GetState().m_nPitchCents) {
            return false;
        }

        m_siren.GetState().m_activeMixer.SetPitchCents(pitchCents);
        m_siren.GetState().m_nPitchCents =
            m_siren.GetState().m_activeMixer.PitchCents();
        return true;
    }

    void UpdatePlayerSirenMixer() {
        const bool pitchChanged = UpdatePlayerSirenPitch();
        const bool shouldMute =
            IsGameAudioPaused() ||
            !PolicePlayerMode(nullptr, nullptr) ||
            m_siren.GetState().m_nLiveState == kNativeSirenOff;
        const bool muteChanged =
            shouldMute != m_siren.GetState().m_bMixerMuted;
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
            // No further HUD tick is guaranteed until resume. Re-resolve the
            // overlay here instead of keeping a HudWidgetArray pointer alive.
            m_hud.HideCustomTargetPanel();
            if (m_config.m_bSirenEnabled) SetPlayerSirenMixerMuted(true);
        }

        m_hooks.m_pSetSoundControlFlag(enabled, flagIndex, source);

        // Restore only after the game has cleared its native pause state. The
        // regular detector remains authoritative if the clear was rejected.
        if (pauseTransition && enabled == 0 && m_config.m_bSirenEnabled) {
            UpdatePlayerSirenMixer();
        }
    }

    void UpdatePoliceSirenBackingState() {
        if (!m_config.m_bSirenEnabled) {
            m_siren.GetState().m_nLiveState = kNativeSirenOff;
            return;
        }
        void* playerSimable = nullptr;
        if (!PolicePlayerMode(nullptr, &playerSimable)) {
            m_siren.GetState().m_nLiveState = kNativeSirenOff;
            return;
        }
        // Retain the exact owner after the race ends. The results screen stops
        // regular HUD updates, but the final audio snapshot can still use this
        // identity to commit the native off sentinel instead of leaving the last
        // gameplay state latched.
        m_siren.GetState().m_pPlayerSimable = playerSimable;

        // The player's siren must follow its police role, not merely the COP*
        // vehicle name. Patrol keeps the voice stopped; native AIPursuit methods
        // switch the adapter state on when the player actually joins a chase.
        // A busted pursuit remains allocated for its post-arrest sequence, so
        // its terminal state must override the still-live participant adapter.
        m_siren.GetState().m_nLiveState =
            PolicePlayerEmergencyEquipmentActive()
                ? m_config.m_nSirenOnState
                : kNativeSirenOff;
        if (!m_siren.GetDiagnostics().m_bConfiguredStateLogged) {
            DebugWrite(
                "player siren follows native IPursuitAI pursuit state");
            m_siren.GetDiagnostics().m_bConfiguredStateLogged = true;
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
            if (!m_siren.GetDiagnostics().m_bCopAudioDumped && IsReadable(body) &&
                *reinterpret_cast<void**>(body) ==
                    reinterpret_cast<void*>(
                        Rebase(game::address::vtable::CopVehicle))) {
                DebugAudioState("AI CopCar", audioState);
                m_siren.GetDiagnostics().m_bCopAudioDumped = true;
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
            if (!m_siren.GetDiagnostics().m_bAudioComponentLogged) {
                DebugWrite("player vehicle audio state found");
                m_siren.GetDiagnostics().m_bAudioComponentLogged = true;
            }
            if (!m_siren.GetDiagnostics().m_bPlayerAudioDumped) {
                DebugAudioState("police player", audioState);
                m_siren.GetDiagnostics().m_bPlayerAudioDumped = true;
            }
            if (!m_siren.GetDiagnostics().m_bControllerDumped) {
                char line[160]{};
                wsprintfA(
                    line,
                    "CARSFX_Siren bind calls observed: %ld",
                    m_siren.GetState().m_nBindCount);
                DebugWrite(line);

                const bool hasPlayerController =
                    IsReadable(
                        m_siren.GetState().m_pController,
                        game::CarSfxSiren::Size) &&
                    IsReadable(
                        m_siren.GetState().m_pOwner,
                        game::CarSfxContainer::MinimumReadableSize) &&
                    IsCarSfxSiren(m_siren.GetState().m_pController) &&
                    m_siren.GetState().m_pOwner->State() == audioState;
                if (hasPlayerController) {
                    DebugSirenController(
                        "police player", m_siren.GetState().m_pController,
                        m_siren.GetState().m_pOwner);
                    DebugSirenMixer(
                        m_siren.GetState().m_pController->ActiveMixer(),
                        m_siren.GetState().m_pController->Voice());
                    DebugWrite(
                        "player CARSFX_Siren is bound to the active audio state");
                } else {
                    DebugWrite(
                        "no current native CARSFX_Siren controller for the player");
                }
                m_siren.GetDiagnostics().m_bControllerDumped = true;
            }
            void* vtable = *reinterpret_cast<void**>(body);
            if (vtable == reinterpret_cast<void*>(
                              Rebase(game::address::vtable::CopVehicle)) &&
                !m_siren.GetDiagnostics().m_bCopBodyLogged) {
                DebugWrite("player uses the native CopCar physics body");
                m_siren.GetDiagnostics().m_bCopBodyLogged = true;
            } else if (
                vtable ==
                    reinterpret_cast<void*>(
                        Rebase(game::address::vtable::PlayerVehicle)) &&
                !m_siren.GetDiagnostics().m_bPlayerBodyLogged) {
                DebugWrite("player uses the native PlayerCar physics body");
                m_siren.GetDiagnostics().m_bPlayerBodyLogged = true;
            } else if (
                vtable ==
                    reinterpret_cast<void*>(
                        Rebase(game::address::vtable::AiVehicle)) &&
                !m_siren.GetDiagnostics().m_bAIBodyLogged) {
                DebugWrite("player uses the native AICar physics body");
                m_siren.GetDiagnostics().m_bAIBodyLogged = true;
            }
            return;
        }
    }

    void OnHudTick(
        void* self, std::uint32_t argument1, std::uint32_t argument2) {
        CHudWidgetArray hud(self);
        TryActivatePendingPoliceHud();
        InstallAbilityKeyPatches();
        UpdateController();
        UpdatePoliceSirenBackingState();
        UpdatePlayerSirenMixer();
        UpdateNativePolicePursuitBoardModel(hud);
        m_hooks.m_pHudTick(self, argument1, argument2);
        cpa::nfs::CPoliceGarage::DeliverPromotionMail();
        // The stock HUD dispatcher looks up the local player's pursuit. Bind
        // the board back to the focused AI racer's pursuit after that pass too;
        // the corrected model is then consumed at the start of the next frame.
        UpdateNativePolicePursuitBoardModel(hud);
        // The stock tick may begin a world transition (or switch an active race
        // to STANDINGS) and then stop ticking this widget. Perform the complete
        // inactive transition now; waiting for a next frame can leave the old
        // AIPursuit referenced by PlayerCar and SoundAI indefinitely.
        if (!PolicePlayerMode(nullptr, nullptr) ||
            !PolicePlayerDrivingSessionActive()) {
            InterlockedExchange(&m_world.m_bPoliceRuntimeActive, 0L);
            UpdateController();
        }
        // A completed race can switch to STANDINGS inside the stock tick. There
        // may be no next HUD tick, so apply the new inactive state immediately.
        UpdatePlayerSirenMixer();
        // Apply after the stock tick so a local-player pursuit writer cannot
        // restore BUSTED/EVADE values during this HUD pass.
        ApplyPursuitHud(hud);
        if (m_policeCareerMenu.HasActivePoliceCareer() &&
            (PolicePlayerDrivingSessionActive() || m_world.m_bPostRaceResultsPending)) {
            if (m_hud.ShowArrestExperience(hud)) return;
        } else {
            m_hud.ClearArrestExperience();
        }
        // This must remain the final operation. EShowResults synchronously
        // replaces the frontend package, invalidating the current HUD object.
        ShowPendingPostRaceResults(hud);
    }

    bool ActivatePoliceHudPackage(
        void* manager,
        std::uint32_t category) {
        if (!manager) return false;
        cpa::nfs::CFEngPackage policeHud("CopPlayerHUD.fng");
        if (policeHud.IsLoaded()) return true;

        const auto loadPackage =
            reinterpret_cast<cpa::hooks::FEngLoadPackageFn>(
                Rebase(game::address::function::FEngLoadPackage));
        if (!loadPackage) return false;
        return loadPackage(
                   manager,
                   policeHud.GetName(),
                   category) != nullptr;
    }

    void TryActivatePendingPoliceHud() {
        if (!m_pendingPoliceHudManager ||
            !m_lzcResourceLoader.IsPoliceHudReady()) {
            return;
        }
        if (!ActivatePoliceHudPackage(
                m_pendingPoliceHudManager,
                m_pendingPoliceHudCategory)) {
            return;
        }
        m_pendingPoliceHudManager = nullptr;
        m_policeHudDeferredLogged = false;
        DebugWrite(
            "deferred CopPlayerHUD.fng activation completed on HUD tick");
    }

    void* OnHudPackageLoad(
        void* manager, const char* packageName,
        std::uint32_t category) {
        using cpa::hooks::FEngLoadPackageFn;
        const auto loadPackage =
            reinterpret_cast<FEngLoadPackageFn>(
                Rebase(
                    game::address::function::
                        FEngLoadPackage));
        const bool singleRaceHud =
            packageName &&
            lstrcmpiA(
                packageName,
                "HUD_SingleRace.fng") == 0;
        if (singleRaceHud) {
            DebugWrite(
                "loading stock HUD_SingleRace.fng at native constructor callsite");
        }
        void* const stockPackage =
            loadPackage(
                manager, packageName, category);
        if (!singleRaceHud) {
            return stockPackage;
        }
        if (!stockPackage) {
            DebugWrite(
                "stock HUD_SingleRace.fng load returned null; "
                "custom panel skipped");
            return nullptr;
        }
        DebugWrite(
            "stock HUD_SingleRace.fng loaded; loading custom overlay");

        cpa::nfs::CFEngPackage policeHud(
            "CopPlayerHUD.fng");
        if (policeHud.IsLoaded()) {
            DebugWrite(
                "CopPlayerHUD.fng already active beside HUD_SingleRace");
            return stockPackage;
        }

        if (m_lzcResourceLoaderInstalled &&
            !m_lzcResourceLoader.IsPoliceHudReady()) {
            m_lzcResourceLoader.EnsurePoliceHudQueued();
            if (!m_lzcResourceLoader.IsPoliceHudReady()) {
                m_pendingPoliceHudManager = manager;
                m_pendingPoliceHudCategory = 0x68u;
                if (!m_policeHudDeferredLogged) {
                    DebugWrite(
                        "CopPlayerHUD.fng activation deferred until "
                        "standalone LZC completes");
                    m_policeHudDeferredLogged = true;
                }
                return stockPackage;
            }
        }

        const bool policePackage =
            ActivatePoliceHudPackage(manager, 0x68u);
        DebugWrite(
            policePackage
                ? "CopPlayerHUD.fng loaded beside HUD_SingleRace.fng"
                : "failed to load CopPlayerHUD.fng beside HUD_SingleRace.fng");
        return stockPackage;
    }

    bool OnFEPackageStartup(
        void* package, void* gameInterface) {
        if (IsReadable(
                package,
                game::layout::FEPackageName +
                    sizeof(const char*))) {
            const char* packageName =
                game::Field<const char*>(
                    package,
                    game::layout::FEPackageName);
            if (IsReadable(packageName, sizeof("MainMenu.fng")) &&
                lstrcmpiA(packageName, "MainMenu.fng") == 0) {
                m_policeCareerMenu.OnMainMenuPackageStartup();
                // Create the next option_N before FEPackage::Startup builds
                // renderer state. UIMain later binds this real package object
                // during BuildOptions, so the stock IconScroller owns all
                // position, scale, alpha and transition animation.
                if (m_mainMenuFramework.IsInstalled() &&
                    !m_mainMenuFramework.
                        PreparePackageSlots(package)) {
                    DebugWrite(
                        "MainMenu framework could not reserve pre-Startup slots");
                }
                // FEPackage::Startup runs on the frontend/main thread. Queue
                // the custom texture resource here instead of mutating the
                // ResourceFile list from the ASI initialization thread.
                if (m_lzcResourceLoaderInstalled) {
                    m_lzcResourceLoader.EnsurePoliceCareerIconQueued();
                }
            }
        }
        if (m_config.m_bPoliceFleetEnabled &&
            CFrontendCareer::IsCareerCarListPackage(
                package)) {
            char line[512]{};
            m_policeCareerMenu.RefreshActiveProfile();
            if (m_policeCareerMenu.HasActivePoliceCareer()) {
                const auto policeState =
                    m_policeCareerProfile.State();
                const auto result =
                    m_frontendCareer.IssueUnlockedPoliceFleet(
                        policeState.ServiceBin(),
                        policeState.nSelectedServiceCar,
                        policeState.nSelectedRacerCar);
                if (!result.profileUnavailable) {
                    m_policeCareerProfile.SynchronizeSelectedCars(
                        result.racerCar, result.serviceCar);
                }
                if (result.profileUnavailable) {
                    DebugWrite(
                        "police fleet: career profile unavailable at car-list startup");
                } else if (result.garageCapacityBlocked) {
                    wsprintfA(
                        line,
                        "police fleet: assignment blocked at career bin %u; garage database capacity is exhausted",
                        static_cast<unsigned>(result.currentBin));
                    DebugWrite(line);
                } else {
                    wsprintfA(
                        line,
                        "police garage isolated: bin=%u unlocked=%u issued=%u existing=%u civilianHidden=%u existingHidden=%u unsupported=%u failed=%u selected=%u car=%X->%X branch(racer/service)=%X/%X masks(i/e/u/f)=%X/%X/%X/%X",
                        static_cast<unsigned>(result.currentBin),
                        static_cast<unsigned>(result.unlocked),
                        static_cast<unsigned>(result.issued),
                        static_cast<unsigned>(result.alreadyIssued),
                        static_cast<unsigned>(result.civilianHidden),
                        static_cast<unsigned>(result.civilianAlreadyHidden),
                        static_cast<unsigned>(result.unsupported),
                        static_cast<unsigned>(result.failed),
                        result.serviceVehicleSelected ? 1u : 0u,
                        result.previousCar,
                        result.selectedCar,
                        result.racerCar,
                        result.serviceCar,
                        result.issuedVehicleMask,
                        result.existingVehicleMask,
                        result.unsupportedVehicleMask,
                        result.failedVehicleMask);
                    DebugWrite(line);
                }
            } else {
                const bool hasPoliceProfile =
                    m_policeCareerProfile.HasActivePoliceProfile();
                const auto policeState = hasPoliceProfile
                    ? m_policeCareerProfile.State()
                    : CPoliceCareerProfile::SState{};
                const auto result =
                    m_frontendCareer.HidePoliceFleetFromCareer(
                        policeState.nSelectedRacerCar,
                        policeState.nSelectedServiceCar);
                if (!result.profileUnavailable && hasPoliceProfile) {
                    m_policeCareerProfile.SynchronizeSelectedCars(
                        result.racerCar, result.serviceCar);
                }
                if (result.profileUnavailable) {
                    DebugWrite(
                        "police fleet isolation: career profile unavailable at car-list startup");
                } else {
                    wsprintfA(
                        line,
                        "ordinary garage restored: policeHidden=%u existingPoliceHidden=%u civilianRestored=%u existingCivilian=%u unsupported=%u civilianSelected=%u car=%X->%X branch(racer/service)=%X/%X masks(h/u)=%X/%X",
                        static_cast<unsigned>(result.hidden),
                        static_cast<unsigned>(result.alreadyHidden),
                        static_cast<unsigned>(result.civilianRestored),
                        static_cast<unsigned>(result.civilianAlreadyVisible),
                        static_cast<unsigned>(result.unsupported),
                        result.civilianSelected ? 1u : 0u,
                        result.previousCar,
                        result.selectedCar,
                        result.racerCar,
                        result.serviceCar,
                        result.hiddenVehicleMask,
                        result.unsupportedVehicleMask);
                    DebugWrite(line);
                }
            }
        }
        const bool started = m_hooks.m_pFEPackageStartup
            ? m_hooks.m_pFEPackageStartup(
                  package, gameInterface)
            : false;
        if (started && IsReadable(package, game::layout::FEPackageName + sizeof(const char*))) {
            const auto* name = game::Field<const char*>(package, game::layout::FEPackageName);
            if (IsReadable(name, sizeof("Car_Select.fng")))
                cpa::nfs::CPoliceGarage::OnPackageReady(name);
        }
        if (started) cpa::nfs::CPoliceGarage::DeliverPromotionMail();
        return started;
    }

    void OnCarSelectRefresh(void* self) {
        if (m_hooks.m_pCarSelectRefresh) {
            m_hooks.m_pCarSelectRefresh(self);
        }
        cpa::nfs::CPoliceGarage::OnRefresh(self);
    }

    void OnCarSelectNotify(
        void* self, std::uint32_t message,
        void* object, std::uint32_t param1,
        std::uint32_t param2) {
        if (cpa::nfs::CPoliceGarage::OnNotify(self, message)) return;
        std::uint32_t soldKey = 0xFFFFFFFFu;
        if (message == 0xA46253BAu && m_policeCareerMenu.HasActivePoliceCareer() &&
            IsReadable(self, 0x38u)) {
            auto* selected = game::Field<void*>(self, 0x34u);
            if (IsReadable(selected, 16u)) soldKey = game::Field<std::uint32_t>(selected, 8u);
        }
        if (m_hooks.m_pCarSelectNotify) {
            m_hooks.m_pCarSelectNotify(
                self, message, object,
                param1, param2);
        }
        // Native keys can be reused after a sale. Only clear statistics when
        // the confirmed sale actually removed the service-car record.
        if (soldKey != 0xFFFFFFFFu && CFrontendCareer::PoliceVehicleIndex(soldKey) >= 4u)
            m_policeCareerProfile.ClearVehicleArrests(soldKey);
        cpa::nfs::CPoliceGarage::OnRefresh(self);
    }

    void* OnFindInterface(
        void* interfaceList, void* handle) {
        if (interfaceList &&
            interfaceList == m_player.GetAIObject() &&
            m_player.GetPursuitAI().comObject ==
                interfaceList) {
            if (handle == m_player.GetInterfaces().m_pAttachable &&
                m_player.GetAttachable().comObject ==
                    interfaceList) {
                void* nativeAttachable =
                    m_hooks.m_pFindInterface
                        ? m_hooks.m_pFindInterface(
                              interfaceList, handle)
                        : nullptr;
                if (nativeAttachable) {
                    if (!m_player.GetDiagnostics().
                            m_bNativeAttachablePreserved) {
                        DebugWrite(
                            "native PlayerCar IAttachable preserved; "
                            "sidecar fallback not required");
                        m_player.GetDiagnostics().
                            m_bNativeAttachablePreserved = true;
                    }
                    return nativeAttachable;
                }
                if (!m_player.GetDiagnostics().m_bAttachableExposed) {
                    DebugWrite(
                        "PlayerCar native IAttachable unavailable; "
                        "sidecar adapter exposed");
                    m_player.GetDiagnostics().m_bAttachableExposed = true;
                }
                return &m_player.GetAttachable();
            }
            if (handle == m_player.GetInterfaces().m_pPursuitAI) {
                if (!m_player.GetDiagnostics().m_bPursuitAIExposed) {
                    DebugWrite(
                        "native game requested player IPursuitAI; "
                        "adapter exposed");
                    m_player.GetDiagnostics().m_bPursuitAIExposed = true;
                }
                return &m_player.GetPursuitAI();
            }
            if (handle == m_player.GetInterfaces().m_pPerpetrator &&
                m_lifecycle.HoldsPoliceRole()) {
                if (!m_player.GetDiagnostics().m_bPerpetratorSuppressed) {
                    DebugWrite(
                        "player IPerpetrator suppressed in police mode");
                    m_player.GetDiagnostics().m_bPerpetratorSuppressed = true;
                }
                return nullptr;
            }
        }
        return m_hooks.m_pFindInterface
            ? m_hooks.m_pFindInterface(interfaceList, handle)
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
            m_pursuit.GetSession().IsJoining()
                ? m_pursuit.GetSession().candidateTarget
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
            PursuitApi::TargetSimable(m_pursuit.PlayerTarget()),
            m_player.GetPursuitAI().inPursuit ? 1 : 0);
        DebugWrite(resultLine);

        const bool targetMatches =
            expectedTarget &&
            taskTarget == expectedTarget;
        const bool nativeCallbackCompleted =
            m_player.GetPursuitAI().inPursuit;
        if (!nativeAddSucceeded ||
            !targetMatches ||
            !nativeCallbackCompleted) {
            if (nativeAddSucceeded) {
                PursuitApi::RemoveVehicle(
                    pursuitTask, playerVehicle);
            }
            ClearPlayerLocalOffenderPursuitLink(playerVehicle);
            m_pursuit.NativePursuit() = nullptr;
            m_pursuit.RegisteredVehicle() = nullptr;
            m_player.GetPursuitAI().StartPatrol();
            m_pursuit.NativeJoinFailed() = true;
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
            m_player.GetPursuitAI().StartPatrol();
            m_pursuit.NativeJoinFailed() = true;
            return;
        }
        m_pursuit.NativePursuit() = pursuitTask;
        m_pursuit.RegisteredVehicle() = playerVehicle;
        m_pursuit.NativeJoinFailed() = false;
        if (m_pursuit.LastRegisteredTask() != pursuitTask) {
            m_pursuit.LastRegisteredTask() = pursuitTask;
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
            m_pursuit.RequestInFlightVehicle();
        if (!IsReadable(playerVehicle, sizeof(void*) * 2)) {
            return;
        }
        AcceptNativePolicePlayerRegistration(
            pursuitTask, playerVehicle,
            nativeAddResult != 0u);
    }

    void OnCopManagerUpdate(void* manager) {
        const CAICopManager copManager(manager);
        if (!PoliceRuntimeHooksActive()) {
            // Cancel the transient broker before the stock manager sees it.
            // Re-presenting an outgoing PlayerCar while GRaceStatus is loading
            // keeps the old AIPursuit activity alive and blocks world teardown.
            CancelOutgoingPolicePlayerPursuitRequest(
                manager);
            SynchronizePoliceBackup(manager);
            m_pursuit.GetRadio().Clear();
            m_pursuit.GetBullhorn().Clear();
            m_hooks.m_pCopManagerUpdate(manager);
            SynchronizePoliceBackup(manager);
            // HUD::Update stops before the pre-race world boundary is fully
            // observable. AICopManager still completes this update, making
            // this the last safe point at which to detach the outgoing
            // PlayerCar from SoundAI and its pursuit.
            CompletePoliceWorldTransitionCleanup();
            return;
        }
        InterlockedExchange(
            &m_world.m_bTransitionCleanupComplete, 0L);
        SynchronizePoliceBackup(manager);
        void* pending = InterlockedCompareExchangePointer(
            &m_pursuit.PendingVehicle(),
            nullptr, nullptr);
        const bool requestFieldReadable =
            copManager.IsValid();
        void* request =
            copManager.GetPursuitRequestVehicle();

        // HUD/controller updates and AICopManager run at different points of the
        // frame. The game's transient request slot may be reset between them.
        // Present our accepted request again immediately before the exact native
        // consumer executes. Never overwrite a request owned by another AI cop.
        if (pending && requestFieldReadable) {
            if (!request) {
                if (copManager.SetPursuitRequestVehicle(
                        pending)) {
                    request = pending;
                }
                if (!m_pursuit.GetDiagnostics().m_bBrokerRearmed) {
                    DebugWrite(
                        "late pursuit broker rearmed PlayerCar request "
                        "for native AICopManager update");
                    m_pursuit.GetDiagnostics().m_bBrokerRearmed = true;
                }
            } else if (
                request != pending &&
                !m_pursuit.GetDiagnostics().m_bBrokerDeferred) {
                DebugWrite(
                    "late pursuit broker deferred PlayerCar request; "
                    "native police unit owns request slot");
                m_pursuit.GetDiagnostics().m_bBrokerDeferred = true;
            }
        }
        m_pursuit.RequestInFlightVehicle() =
            request && request == pending
                ? request
                : nullptr;
        if (IsReadable(m_player.GetVehicle())) {
            m_player.GetPursuitAI().SetNativePursuitRetention(
                ShouldRetainPolicePlayerPursuitMembership(
                    m_player.GetVehicle()));
        } else {
            m_player.GetPursuitAI().SetNativePursuitRetention(false);
        }
        m_hooks.m_pCopManagerUpdate(manager);
        SynchronizePoliceBackup(manager, true);

        if (m_pursuit.RequestInFlightVehicle()) {
            InterlockedCompareExchangePointer(
                &m_pursuit.PendingVehicle(),
                nullptr,
                m_pursuit.RequestInFlightVehicle());
        }
        m_pursuit.RequestInFlightVehicle() = nullptr;
        if (IsReadable(m_player.GetVehicle())) {
            const DWORD now = GetTickCount();
            ReconcilePolicePlayerPursuitMembership(
                m_player.GetVehicle());
            SynchronizePolicePlayerPursuit(
                m_player.GetVehicle(),
                now);
            UpdatePlayerPursuitObservation(
                m_player.GetVehicle(),
                now);
        }
        SynchronizePoliceRadioContext();
    }


    bool AnyPoliceHasDirectViewOf(void* vehicle) {
        const CIVehicle racer(vehicle);
        const CIVehicle player(m_player.GetVehicle());
        if (player.IsValid() && player.IsActive() && !player.IsDestroyed() &&
            player.HasDirectViewOf(racer)) return true;

        int count = 0;
        auto** components = ActiveVehicleComponents(&count);
        if (!components) return false;
        for (int i = 0; i < count; ++i) {
            const auto* component = components[i];
            if (!IsReadable(component,
                    game::ActiveVehicleAudioComponent::MinimumReadableSize)) continue;
            auto* body = component->Vehicle();
            if (!IsReadable(body, game::PhysicsVehicle::MinimumReadableSize)) continue;
            const auto cop = CSimable(body->Simable()).GetVehicle();
            if (!cop.IsValid() || cop.GetNativeObject() == vehicle ||
                cop.GetNativeObject() == player.GetNativeObject() ||
                !cop.IsPoliceVehicle() || !cop.IsActive() || cop.IsDestroyed()) continue;
            if (cop.HasDirectViewOf(racer)) return true;
        }
        return false;
    }

    static bool CPA_THISCALL HookMinimapRacerIsActive(void* vehicle) {
        auto& self = Instance();
        if (!CIVehicle(vehicle).IsActive()) return false;
        for (int i = 0; i < self.m_pursuit.TargetCount(); ++i) {
            const auto& target = self.m_pursuit.GetTargets()[i];
            if (target.vehicle == vehicle && target.arrestedInFreeRoam &&
                target.worldGeneration == self.m_lifecycle.GetWorldGeneration()) {
                return false;
            }
        }
        if (!self.m_hud.GetState().m_bPoliceMinimapEnabled) return true;
        const bool visible = self.AnyPoliceHasDirectViewOf(vehicle);
        if (CIVehicle(vehicle).GetSimable().GetNativeObject() ==
                self.m_pursuit.GetSession().activeTarget) {
            static DWORD lastLogAt = 0;
            const DWORD now = GetTickCount();
            if (now - lastLogAt >= 2000) {
                lastLogAt = now;
                char line[160]{};
                wsprintfA(line,
                    "minimap target visibility: vehicle=%p directView=%d marker=%s",
                    vehicle, visible ? 1 : 0, visible ? "shown" : "hidden");
                self.DebugWrite(line);
            }
        }
        return visible;
    }

    bool InstallArrestedRacerMinimapHook() {
        if (m_hooks.m_bArrestedRacerMinimapInstalled) return true;
        // Only the racer marker list's IsActive call is redirected. Native
        // code skips this vehicle, packs remaining markers, then hides unused slots.
        constexpr std::uint8_t expected[] = {0xFF, 0x92, 0x88, 0, 0, 0};
        std::uint8_t replacement[] = {0xE8, 0, 0, 0, 0, 0x90};
        constexpr auto address = game::address::callsite::MinimapRacerIsActive;
        const auto displacement = static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(&HookMinimapRacerIsActive) -
            static_cast<std::intptr_t>(Rebase(address) + 5));
        std::memcpy(replacement + 1, &displacement, sizeof(displacement));
        if (!cpa::CodePatcher::Patch(address, expected, replacement,
                sizeof(expected), false)) {
            DebugWrite("minimap racer filter signature mismatch; arrest and visibility filters disabled");
            return false;
        }
        m_hooks.m_bArrestedRacerMinimapInstalled = true;
        DebugWrite("native minimap racer arrest and direct visibility filters installed");
        return true;
    }

    static void CPA_THISCALL HookMinimapUpdatePolice(void* minimap, void* vehicle) {
        auto& self = Instance();
        using UpdateFn = void(CPA_THISCALL*)(void*, void*);
        const auto update = reinterpret_cast<UpdateFn>(self.Rebase(0x00579E00u));
        if (!self.m_hud.GetState().m_bPoliceMinimapEnabled) {
            update(minimap, vehicle);
            return;
        }
        // The native police-marker pass reads this byte at 579E48h,
        // 579EE5h and 579FE3h's preceding gate. It bypasses both the
        // player's pursuit/cooldown gate and individual cop detection gates.
        // Scope the override to this drawing call, never the whole HUD tick.
        auto& showAll = *reinterpret_cast<std::uint8_t*>(self.Rebase(0x0091CF00u));
        const auto saved = showAll;
        showAll = 1;
        update(minimap, vehicle);
        showAll = saved;
    }

    bool InstallPoliceMinimapVisibilityHook() {
        if (m_hooks.m_bPoliceMinimapVisibilityInstalled) return true;
        constexpr std::uint8_t gate[] = {0x8A, 0x0D, 0x00, 0xCF, 0x91, 0x00};
        const auto* gateAddress = reinterpret_cast<const void*>(Rebase(0x00579E48u));
        if (!IsReadable(gateAddress, sizeof(gate)) ||
            std::memcmp(gateAddress, gate, sizeof(gate)) != 0) {
            DebugWrite("police minimap visibility signature mismatch; override disabled");
            return false;
        }
        constexpr std::uint8_t expected[] = {0xE8, 0xFE, 0xC0, 0xFD, 0xFF};
        std::uint8_t replacement[] = {0xE8, 0, 0, 0, 0};
        constexpr auto address = game::address::callsite::MinimapUpdatePolice;
        const auto displacement = static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(&HookMinimapUpdatePolice) -
            static_cast<std::intptr_t>(Rebase(address) + 5));
        std::memcpy(replacement + 1, &displacement, sizeof(displacement));
        if (!cpa::CodePatcher::Patch(address, expected, replacement,
                sizeof(expected), false)) {
            DebugWrite("police minimap call signature mismatch; override disabled");
            return false;
        }
        m_hooks.m_bPoliceMinimapVisibilityInstalled = true;
        DebugWrite("police minimap markers enabled for patrol and pursuit");
        return true;
    }

    void OnMinimapTick(
        void* self, void* player) {
        m_world.m_bInsideMinimapTick = true;
        m_hooks.m_pMinimapTick(self, player);

        // Keep the native local-player route intact. HudMinimap owns dedicated
        // PLAYERCARINDICATOR objects at +0x90/+0x94; they are not part of the
        // generic AI-cop marker array. Recolor those objects after the stock
        // tick instead of trying to route PlayerCar through an AI marker slot.
        CHudMinimap minimap(self);
        ApplyPolicePlayerMinimapStyle(minimap);
        m_world.m_bInsideMinimapTick = false;
    }

    bool OnBuildVehicleAudioSnapshot(
        game::ActiveVehicleAudioComponent* component,
        game::VehicleAudioSnapshot* snapshot) {
        const bool built =
            m_hooks.m_pBuildVehicleAudioSnapshot(component, snapshot);
        if (!m_siren.GetDiagnostics().m_bSnapshotHookHit) {
            DebugWrite("final vehicle audio snapshot hook is receiving frames");
            m_siren.GetDiagnostics().m_bSnapshotHookHit = true;
        }

        if (!built || !m_config.m_bSirenEnabled ||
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
            policeMode ? activePlayerSimable : m_siren.GetState().m_pPlayerSimable;
        if (!sirenOwnerSimable ||
            vehicle->Simable() != sirenOwnerSimable) {
            return built;
        }

        // Explicitly write the native off sentinel after gameplay. In this
        // executable, zero is still an active siren mode; only -1 makes
        // CARSFX_Siren destroy its AudioVoice and stop the entire 0x61A8
        // event.
        snapshot->SirenMode() =
            policeMode ? m_siren.GetState().m_nLiveState : kNativeSirenOff;
        if (!m_siren.GetDiagnostics().m_bStateApplied) {
            DebugWrite("final player siren mode committed to audio snapshot");
            m_siren.GetDiagnostics().m_bStateApplied = true;
        }
        return built;
    }

    void OnInitializeCarSfxContainer(
        void* self, std::uint32_t componentMask) {
        m_hooks.m_pInitializeCarSfxContainer(self, componentMask);
        if (!IsReadable(
                self, game::CarSfxContainer::MinimumReadableSize)) {
            return;
        }
        m_siren.RecordContainer(self);
    }

    void OnCarSfxSirenBind(void* self, void* owner) {
        m_hooks.m_pCarSfxSirenBind(self, owner);
        auto* siren = static_cast<game::CarSfxSiren*>(self);
        auto* container = static_cast<game::CarSfxContainer*>(owner);
        if (!IsReadable(siren, game::CarSfxSiren::Size) ||
            !IsReadable(
                container,
                game::CarSfxContainer::MinimumReadableSize)) {
            return;
        }
        InterlockedIncrement(&m_siren.GetState().m_nBindCount);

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
        if (!m_config.m_bEnabled || !m_config.m_bSirenEnabled) return;
        m_siren.GetState().m_pController = siren;
        m_siren.GetState().m_pOwner = container;
        if (!m_siren.GetDiagnostics().m_bNativeBindLogged) {
            DebugWrite(
                "native player CARSFX_Siren bound before mixer initialization");
            m_siren.GetDiagnostics().m_bNativeBindLogged = true;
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
            m_hooks.m_pSetCopGoal(self, requestedTarget, requestedSimable);
            return;
        }
        void* candidate = requestedSimable;
        if (!candidate) candidate = PursuitApi::TargetSimable(requestedTarget);
        if (candidate != playerSimable) {
            m_hooks.m_pSetCopGoal(self, requestedTarget, requestedSimable);
            return;
        }
        if (m_pursuit.TargetCount() == 0) {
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
            m_hooks.m_pSetCopGoal(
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
        m_hooks.m_pScriptSpawnCop(
            requestedElement, vehicleName, inPursuit, roadBlock);
        if (roadBlock &&
            m_pursuit.GetSession().IsActive() &&
            requestedElement ==
                m_pursuit.GetSession().activeTarget &&
            PursuitApi::IsSupported(
                m_pursuit.GetSession().activePursuit)) {
            m_pursuit.GetRadio().QueueRoadblockReport(
                m_pursuit.GetSession().activePursuit,
                GetTickCount());
            DebugWrite(
                "roadblock spawned; native RoadblockFlow report queued");
        }
    }

    void OnKnockoutRacer(void* racerSimable) {
        void* player = nullptr;
        if (!m_race.GetRuntime().m_bResolutionInProgress &&
            PoliceArrestRaceActive() && PolicePlayerMode(nullptr, &player) &&
            (!racerSimable || racerSimable == player)) {
            // This script function also stops the vehicle and sends event 3.
            // Clearing GRacerInfo::mKnockedOut afterwards is too late.
            return;
        }
        m_hooks.m_pKnockoutRacer(racerSimable);
    }

    bool InstallKnockoutRacerDetour() {
        if (m_hooks.m_pKnockoutRacer) return true;
        constexpr auto address = game::address::function::KnockoutRacer;
        constexpr std::size_t size = sizeof(kExpectedKnockoutRacerPrologue);
        auto* target = reinterpret_cast<std::uint8_t*>(Rebase(address));
        if (!cpa::GameMemory::IsExecutableAddress(target) ||
            !IsReadable(target, size) ||
            std::memcmp(target, kExpectedKnockoutRacerPrologue, size) != 0) {
            DebugWrite("KnockoutRacer signature mismatch; police elimination guard disabled");
            return false;
        }
        auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
            nullptr, size + 5, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        if (!trampoline) return false;
        std::memcpy(trampoline, target, size);
        cpa::CodePatcher::WriteRelativeJump(trampoline + size, target + size);
        FlushInstructionCache(GetCurrentProcess(), trampoline, size + 5);
        std::uint8_t replacement[size];
        std::memset(replacement, 0x90, size);
        replacement[0] = 0xE9;
        const auto displacement = static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(&HookKnockoutRacer) -
            reinterpret_cast<std::intptr_t>(target + 5));
        std::memcpy(replacement + 1, &displacement, sizeof(displacement));
        m_hooks.m_pKnockoutRacer = reinterpret_cast<KnockoutRacerFn>(trampoline);
        if (!cpa::CodePatcher::Patch(address, kExpectedKnockoutRacerPrologue,
                replacement, size, false)) {
            m_hooks.m_pKnockoutRacer = nullptr;
            VirtualFree(trampoline, 0, MEM_RELEASE);
            return false;
        }
        DebugWrite("police player knockout guard installed");
        return true;
    }

    int OnNotifyRaceFinished(void* racerSimable) {
        if (!m_hooks.m_pNotifyRaceFinished) return 0;
        void* playerSimable = nullptr;
        if (m_race.GetRuntime().m_bResolutionInProgress ||
            !PoliceArrestRaceActive() ||
            !PolicePlayerMode(nullptr, &playerSimable)) {
            return m_hooks.m_pNotifyRaceFinished(racerSimable);
        }
        // Native null means PlayerCar, not an unrelated participant.
        if (!racerSimable || racerSimable == playerSimable) {
            if (!m_race.GetRuntime().m_bFinishSuppressionLogged) {
                DebugWrite("ignored PlayerCar finish in police race; arrest objective remains active");
                m_race.GetRuntime().m_bFinishSuppressionLogged = true;
            }
            return 0;
        }
        const auto race = CRaceStatus::Get();
        const auto racer = race.FindRacer(racerSimable);
        if (!racer.IsValid()) {
            return m_hooks.m_pNotifyRaceFinished(racerSimable);
        }
        if (racer.IsBusted() ||
            m_race.IsArrestedOpponent(race.GetParameters(), racerSimable)) {
            return 0;
        }
        if (m_race.AddFinishedOpponent(race.GetParameters(), racerSimable)) {
            racer.PublishFinished();
            DebugWrite("racer finished; removed from police targets; objective continues");
        }
        // The original sends event 4 to the racing script, which can eliminate
        // the last PlayerCar or end the event before the arrest controller runs.
        return 0;
    }

    bool InstallNotifyRaceFinishedDetour() {
        if (m_hooks.m_bNotifyRaceFinishedInstalled) {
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
        m_hooks.m_pNotifyRaceFinishedTrampoline = trampoline;
        m_hooks.m_pNotifyRaceFinished =
            reinterpret_cast<NotifyRaceFinishedFn>(
                trampoline);

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                target, stolenSize,
                PAGE_EXECUTE_READWRITE,
                &oldProtect)) {
            m_hooks.m_pNotifyRaceFinished = nullptr;
            m_hooks.m_pNotifyRaceFinishedTrampoline = nullptr;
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

        m_hooks.m_bNotifyRaceFinishedInstalled = true;
        DebugWrite(
            "police Sprint/Circuit finish-rule hook installed");
        return true;
    }

    bool InstallScriptSpawnCopDetour() {
        if (m_hooks.m_bScriptSpawnCopInstalled) return true;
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
        m_hooks.m_pScriptSpawnCopTrampoline = trampoline;
        m_hooks.m_pScriptSpawnCop =
            reinterpret_cast<ScriptSpawnCopFn>(trampoline);

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                target, stolenSize, PAGE_EXECUTE_READWRITE,
                &oldProtect)) {
            m_hooks.m_pScriptSpawnCop = nullptr;
            m_hooks.m_pScriptSpawnCopTrampoline = nullptr;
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

        m_hooks.m_bScriptSpawnCopInstalled = true;
        DebugWrite(
            "script SpawnCop origin redirected to focused AI racer");
        return true;
    }

    bool InstallMusicFlowSetControlDetour() {
        if (m_hooks.m_bMusicFlowSetControlInstalled) return true;
        auto* target = reinterpret_cast<std::uint8_t*>(
            Rebase(game::address::function::MusicFlowSetControl));
        if (!IsReadable(
                target,
                sizeof(kExpectedMusicFlowSetControlPrologue)) ||
            std::memcmp(
                target,
                kExpectedMusicFlowSetControlPrologue,
                sizeof(kExpectedMusicFlowSetControlPrologue)) != 0) {
            DebugWrite(
                "MusicFlow Control signature mismatch; pursuit stem arbitration disabled");
            return false;
        }

        // mov eax,[absolute] + test eax,eax. Stop before the relative JE so
        // the trampoline contains no relocated branch.
        constexpr std::size_t stolenSize = 7u;
        auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
            nullptr, stolenSize + 5u,
            MEM_COMMIT | MEM_RESERVE,
            PAGE_EXECUTE_READWRITE));
        if (!trampoline) return false;
        std::memcpy(trampoline, target, stolenSize);
        trampoline[stolenSize] = 0xE9;
        const std::int32_t jumpBack = static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(target + stolenSize) -
            reinterpret_cast<std::intptr_t>(
                trampoline + stolenSize + 5u));
        std::memcpy(
            trampoline + stolenSize + 1u,
            &jumpBack, sizeof(jumpBack));
        m_hooks.m_pMusicFlowSetControlTrampoline = trampoline;
        m_hooks.m_pMusicFlowSetControl =
            reinterpret_cast<MusicFlowSetControlFn>(trampoline);

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                target, stolenSize,
                PAGE_EXECUTE_READWRITE,
                &oldProtect)) {
            m_hooks.m_pMusicFlowSetControl = nullptr;
            m_hooks.m_pMusicFlowSetControlTrampoline = nullptr;
            VirtualFree(trampoline, 0, MEM_RELEASE);
            return false;
        }
        target[0] = 0xE9;
        const std::int32_t jumpToHook = static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(
                &HookMusicFlowSetControl) -
            reinterpret_cast<std::intptr_t>(target + 5u));
        std::memcpy(
            target + 1u,
            &jumpToHook, sizeof(jumpToHook));
        for (std::size_t index = 5u;
             index < stolenSize; ++index) {
            target[index] = 0x90;
        }
        DWORD ignored = 0;
        VirtualProtect(
            target, stolenSize,
            oldProtect, &ignored);
        FlushInstructionCache(
            GetCurrentProcess(), target, stolenSize);

        m_hooks.m_bMusicFlowSetControlInstalled = true;
        DebugWrite(
            "MusicFlow Control arbitration hook installed");
        return true;
    }

    bool InstallMusicFlowStopInteractiveDetour() {
        if (m_hooks.m_bMusicFlowStopInteractiveInstalled) return true;
        auto* target = reinterpret_cast<std::uint8_t*>(
            Rebase(
                game::address::function::
                    MusicFlowStopInteractive));
        constexpr std::size_t stolenSize =
            sizeof(kExpectedMusicFlowStopInteractivePrologue);
        if (!IsReadable(target, stolenSize) ||
            std::memcmp(
                target,
                kExpectedMusicFlowStopInteractivePrologue,
                stolenSize) != 0) {
            DebugWrite(
                "MusicFlow StopInteractive signature mismatch; pursuit score hold disabled");
            return false;
        }

        // push ebx; push esi; mov esi,ecx; mov eax,[esi+148h].  The copied
        // instructions have no relative operands and can execute unchanged in
        // the trampoline.
        auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
            nullptr, stolenSize + 5u,
            MEM_COMMIT | MEM_RESERVE,
            PAGE_EXECUTE_READWRITE));
        if (!trampoline) return false;
        std::memcpy(trampoline, target, stolenSize);
        trampoline[stolenSize] = 0xE9;
        const std::int32_t jumpBack = static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(target + stolenSize) -
            reinterpret_cast<std::intptr_t>(
                trampoline + stolenSize + 5u));
        std::memcpy(
            trampoline + stolenSize + 1u,
            &jumpBack, sizeof(jumpBack));
        m_hooks.m_pMusicFlowStopInteractiveTrampoline = trampoline;
        m_hooks.m_pMusicFlowStopInteractive =
            reinterpret_cast<MusicFlowStopInteractiveFn>(trampoline);

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                target, stolenSize,
                PAGE_EXECUTE_READWRITE,
                &oldProtect)) {
            m_hooks.m_pMusicFlowStopInteractive = nullptr;
            m_hooks.m_pMusicFlowStopInteractiveTrampoline = nullptr;
            VirtualFree(trampoline, 0, MEM_RELEASE);
            return false;
        }
        target[0] = 0xE9;
        const std::int32_t jumpToHook = static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(
                &HookMusicFlowStopInteractive) -
            reinterpret_cast<std::intptr_t>(target + 5u));
        std::memcpy(
            target + 1u, &jumpToHook,
            sizeof(jumpToHook));
        for (std::size_t index = 5u;
             index < stolenSize; ++index) {
            target[index] = 0x90;
        }
        DWORD ignored = 0;
        VirtualProtect(
            target, stolenSize,
            oldProtect, &ignored);
        FlushInstructionCache(
            GetCurrentProcess(), target, stolenSize);

        m_hooks.m_bMusicFlowStopInteractiveInstalled = true;
        m_interactiveMusic.SetStopInteractiveOriginal(
            m_hooks.m_pMusicFlowStopInteractive);
        DebugWrite(
            "MusicFlow active-pursuit StopInteractive guard installed");
        return true;
    }

    bool InstallMusicFlowStartLicensedDetour() {
        if (m_hooks.m_bMusicFlowStartLicensedInstalled) return true;
        auto* target = reinterpret_cast<std::uint8_t*>(
            Rebase(
                game::address::function::
                    MusicFlowStartLicensed));
        constexpr std::size_t stolenSize =
            sizeof(kExpectedMusicFlowStartLicensedPrologue);
        if (!IsReadable(target, stolenSize) ||
            std::memcmp(
                target,
                kExpectedMusicFlowStartLicensedPrologue,
                stolenSize) != 0) {
            DebugWrite(
                "MusicFlow StartLicensed signature mismatch; licensed takeover guard disabled");
            return false;
        }

        // push esi; mov esi,ecx; mov eax,[esi+148h].  This is the complete
        // branch-free prologue preceding the mode-2 write.
        auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
            nullptr, stolenSize + 5u,
            MEM_COMMIT | MEM_RESERVE,
            PAGE_EXECUTE_READWRITE));
        if (!trampoline) return false;
        std::memcpy(trampoline, target, stolenSize);
        trampoline[stolenSize] = 0xE9;
        const std::int32_t jumpBack = static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(target + stolenSize) -
            reinterpret_cast<std::intptr_t>(
                trampoline + stolenSize + 5u));
        std::memcpy(
            trampoline + stolenSize + 1u,
            &jumpBack, sizeof(jumpBack));
        m_hooks.m_pMusicFlowStartLicensedTrampoline = trampoline;
        m_hooks.m_pMusicFlowStartLicensed =
            reinterpret_cast<MusicFlowStartLicensedFn>(trampoline);

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                target, stolenSize,
                PAGE_EXECUTE_READWRITE,
                &oldProtect)) {
            m_hooks.m_pMusicFlowStartLicensed = nullptr;
            m_hooks.m_pMusicFlowStartLicensedTrampoline = nullptr;
            VirtualFree(trampoline, 0, MEM_RELEASE);
            return false;
        }
        target[0] = 0xE9;
        const std::int32_t jumpToHook = static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(
                &HookMusicFlowStartLicensed) -
            reinterpret_cast<std::intptr_t>(target + 5u));
        std::memcpy(
            target + 1u, &jumpToHook,
            sizeof(jumpToHook));
        for (std::size_t index = 5u;
             index < stolenSize; ++index) {
            target[index] = 0x90;
        }
        DWORD ignored = 0;
        VirtualProtect(
            target, stolenSize,
            oldProtect, &ignored);
        FlushInstructionCache(
            GetCurrentProcess(), target, stolenSize);

        m_hooks.m_bMusicFlowStartLicensedInstalled = true;
        DebugWrite(
            "MusicFlow active-pursuit StartLicensed guard installed");
        return true;
    }

    bool InstallEaxCopLostVisualHook() {
        if (m_hooks.m_bEaxCopLostVisualInstalled) return true;
        auto** table = reinterpret_cast<void**>(
            Rebase(game::address::vtable::EaxCop));
        void** slot = table + game::slot::EaxCopLostVisual;
        void* expected = reinterpret_cast<void*>(
            Rebase(game::address::function::EaxCopLostVisual));
        if (!IsReadable(slot, sizeof(*slot)) ||
            *slot != expected ||
            !IsReadable(
                expected,
                sizeof(kExpectedEaxCopLostVisualPrologue)) ||
            std::memcmp(
                expected,
                kExpectedEaxCopLostVisualPrologue,
                sizeof(kExpectedEaxCopLostVisualPrologue)) != 0) {
            DebugWrite(
                "EAXCop LostVisual vtable mismatch; hand-off suppression disabled");
            return false;
        }

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                slot, sizeof(*slot),
                PAGE_READWRITE, &oldProtect)) {
            return false;
        }
        m_hooks.m_pEaxCopLostVisual =
            reinterpret_cast<EaxCopLostVisualFn>(*slot);
        *slot = reinterpret_cast<void*>(
            &HookEaxCopLostVisual);
        DWORD ignored = 0;
        VirtualProtect(
            slot, sizeof(*slot),
            oldProtect, &ignored);
        FlushInstructionCache(
            GetCurrentProcess(), slot, sizeof(*slot));

        m_hooks.m_bEaxCopLostVisualInstalled = true;
        DebugWrite(
            "EAXCop LostVisual hand-off guard installed");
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
        m_hooks.m_pSetCopGoalTrampoline = trampoline;
        m_hooks.m_pSetCopGoal = reinterpret_cast<SetCopGoalFn>(trampoline);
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
        m_hooks.m_pHudTick = reinterpret_cast<HudTickFn>(*slot);
        *slot = reinterpret_cast<void*>(&HookHudTick);
        DWORD ignored = 0;
        VirtualProtect(slot, sizeof(void*), oldProtect, &ignored);
        FlushInstructionCache(GetCurrentProcess(), slot, sizeof(void*));
        DebugWrite("HUD pursuit controller hook installed");
        return true;
    }

    bool InstallFEPackageStartupHook() {
        if (m_hooks.m_bFEPackageStartupInstalled ||
            (!m_config.m_bPoliceFleetEnabled &&
             !m_config.m_bPoliceCareerMenuEnabled)) {
            return true;
        }
        auto* target = reinterpret_cast<std::uint8_t*>(
            Rebase(
                game::address::function::
                    FEPackageStartup));
        constexpr std::size_t stolenSize =
            sizeof(kExpectedFEPackageStartupPrologue);
        if (!IsReadable(target, stolenSize) ||
            std::memcmp(
                target,
                kExpectedFEPackageStartupPrologue,
                stolenSize) != 0) {
            DebugWrite(
                "FEPackage Startup signature mismatch; frontend extensions disabled");
            return false;
        }

        auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
            nullptr, stolenSize + 5u,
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
                    trampoline + stolenSize + 5u));
        std::memcpy(
            trampoline + stolenSize + 1u,
            &jumpBack,
            sizeof(jumpBack));
        m_hooks.m_pFEPackageStartupTrampoline = trampoline;
        m_hooks.m_pFEPackageStartup =
            reinterpret_cast<FEPackageStartupFn>(trampoline);

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                target,
                stolenSize,
                PAGE_EXECUTE_READWRITE,
                &oldProtect)) {
            m_hooks.m_pFEPackageStartup = nullptr;
            m_hooks.m_pFEPackageStartupTrampoline = nullptr;
            VirtualFree(trampoline, 0, MEM_RELEASE);
            return false;
        }
        target[0] = 0xE9;
        const std::int32_t jumpToHook =
            static_cast<std::int32_t>(
                reinterpret_cast<std::intptr_t>(
                    &HookFEPackageStartup) -
                reinterpret_cast<std::intptr_t>(
                    target + 5u));
        std::memcpy(
            target + 1u,
            &jumpToHook,
            sizeof(jumpToHook));
        for (std::size_t index = 5u;
             index < stolenSize;
             ++index) {
            target[index] = 0x90;
        }
        DWORD ignored = 0;
        VirtualProtect(
            target,
            stolenSize,
            oldProtect,
            &ignored);
        FlushInstructionCache(
            GetCurrentProcess(),
            target,
            stolenSize);

        m_hooks.m_bFEPackageStartupInstalled = true;
        DebugWrite(
            "frontend package Startup hook installed");
        return true;
    }

    bool InstallCarSelectRefreshHook() {
        if (m_hooks.m_bCarSelectRefreshInstalled ||
            !m_config.m_bPoliceCareerMenuEnabled) {
            return true;
        }
        auto* target = reinterpret_cast<std::uint8_t*>(
            Rebase(
                game::address::function::
                    CarSelectRefresh));
        constexpr std::size_t stolenSize =
            sizeof(kExpectedCarSelectRefreshPrologue);
        if (!IsReadable(target, stolenSize) ||
            std::memcmp(
                target,
                kExpectedCarSelectRefreshPrologue,
                stolenSize) != 0) {
            DebugWrite(
                "Car Select refresh signature mismatch; Police Motor Pool presentation disabled");
            return false;
        }

        auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
            nullptr, stolenSize + 5u,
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
                    trampoline + stolenSize + 5u));
        std::memcpy(
            trampoline + stolenSize + 1u,
            &jumpBack,
            sizeof(jumpBack));
        m_hooks.m_pCarSelectRefreshTrampoline = trampoline;
        m_hooks.m_pCarSelectRefresh =
            reinterpret_cast<CarSelectRefreshFn>(trampoline);

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                target,
                stolenSize,
                PAGE_EXECUTE_READWRITE,
                &oldProtect)) {
            m_hooks.m_pCarSelectRefresh = nullptr;
            m_hooks.m_pCarSelectRefreshTrampoline = nullptr;
            VirtualFree(trampoline, 0, MEM_RELEASE);
            return false;
        }
        target[0] = 0xE9;
        const std::int32_t jumpToHook =
            static_cast<std::int32_t>(
                reinterpret_cast<std::intptr_t>(
                    &HookCarSelectRefresh) -
                reinterpret_cast<std::intptr_t>(
                    target + 5u));
        std::memcpy(
            target + 1u,
            &jumpToHook,
            sizeof(jumpToHook));
        for (std::size_t index = 5u;
             index < stolenSize;
             ++index) {
            target[index] = 0x90;
        }
        DWORD ignored = 0;
        VirtualProtect(
            target,
            stolenSize,
            oldProtect,
            &ignored);
        FlushInstructionCache(
            GetCurrentProcess(),
            target,
            stolenSize);

        m_hooks.m_bCarSelectRefreshInstalled = true;
        DebugWrite(
            "Police Motor Pool Car Select refresh hook installed");
        return true;
    }

    bool InstallCarSelectNotifyHook() {
        if (m_hooks.m_bCarSelectNotifyInstalled ||
            !m_config.m_bPoliceCareerMenuEnabled) {
            return true;
        }
        auto* target = reinterpret_cast<std::uint8_t*>(
            Rebase(
                game::address::function::
                    CarSelectNotify));
        constexpr std::size_t stolenSize =
            sizeof(kExpectedCarSelectNotifyPrologue);
        if (!IsReadable(target, stolenSize) ||
            std::memcmp(
                target,
                kExpectedCarSelectNotifyPrologue,
                stolenSize) != 0) {
            DebugWrite(
                "Car Select Notify signature mismatch; Police Motor Pool Sell guard disabled");
            return false;
        }

        auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
            nullptr, stolenSize + 5u,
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
                    trampoline + stolenSize + 5u));
        std::memcpy(
            trampoline + stolenSize + 1u,
            &jumpBack,
            sizeof(jumpBack));
        m_hooks.m_pCarSelectNotifyTrampoline = trampoline;
        m_hooks.m_pCarSelectNotify =
            reinterpret_cast<CarSelectNotifyFn>(trampoline);

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                target,
                stolenSize,
                PAGE_EXECUTE_READWRITE,
                &oldProtect)) {
            m_hooks.m_pCarSelectNotify = nullptr;
            m_hooks.m_pCarSelectNotifyTrampoline = nullptr;
            VirtualFree(trampoline, 0, MEM_RELEASE);
            return false;
        }
        target[0] = 0xE9;
        const std::int32_t jumpToHook =
            static_cast<std::int32_t>(
                reinterpret_cast<std::intptr_t>(
                    &HookCarSelectNotify) -
                reinterpret_cast<std::intptr_t>(
                    target + 5u));
        std::memcpy(
            target + 1u,
            &jumpToHook,
            sizeof(jumpToHook));
        DWORD ignored = 0;
        VirtualProtect(
            target,
            stolenSize,
            oldProtect,
            &ignored);
        FlushInstructionCache(
            GetCurrentProcess(),
            target,
            stolenSize);

        m_hooks.m_bCarSelectNotifyInstalled = true;
        DebugWrite(
            "Police Motor Pool Car Select Sell guard installed");
        return true;
    }

    bool InstallHudPackageLoadHook() {
        if (m_hooks.m_bHudPackageLoadInstalled) {
            return true;
        }
        auto* call =
            reinterpret_cast<std::uint8_t*>(
                Rebase(
                    game::address::callsite::
                        HudPackageLoad));
        if (!IsReadable(
                call,
                sizeof(kExpectedHudPackageLoadCall)) ||
            std::memcmp(
                call,
                kExpectedHudPackageLoadCall,
                sizeof(kExpectedHudPackageLoadCall)) != 0) {
            DebugWrite(
                "HUD package-load callsite mismatch; "
                "custom police panel disabled");
            return false;
        }

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                call,
                sizeof(kExpectedHudPackageLoadCall),
                PAGE_EXECUTE_READWRITE,
                &oldProtect)) {
            return false;
        }
        call[0] = 0xE8;
        const std::int32_t displacement =
            static_cast<std::int32_t>(
                reinterpret_cast<std::intptr_t>(
                    &HookHudPackageLoad) -
                reinterpret_cast<std::intptr_t>(
                    call + 5));
        std::memcpy(
            call + 1,
            &displacement,
            sizeof(displacement));
        DWORD ignored = 0;
        VirtualProtect(
            call,
            sizeof(kExpectedHudPackageLoadCall),
            oldProtect,
            &ignored);
        FlushInstructionCache(
            GetCurrentProcess(),
            call,
            sizeof(kExpectedHudPackageLoadCall));
        m_hooks.m_bHudPackageLoadInstalled = true;
        DebugWrite(
            "HUD package sibling-load hook installed at speed.exe+0x1A6754");
        return true;
    }

    bool InstallMinimapTickHook() {
        if (m_hooks.m_bMinimapInstalled) return true;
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
        m_hooks.m_pMinimapTick =
            reinterpret_cast<MinimapTickFn>(*slot);
        *slot = reinterpret_cast<void*>(&HookMinimapTick);
        DWORD ignored = 0;
        VirtualProtect(
            slot, sizeof(void*), oldProtect, &ignored);
        FlushInstructionCache(
            GetCurrentProcess(), slot, sizeof(void*));
        m_hooks.m_bMinimapInstalled = true;
        DebugWrite(
            "police-player patrol minimap hook installed");
        return true;
    }

    bool InstallFindInterfaceHook() {
        if (m_hooks.m_bFindInterfaceInstalled) return true;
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
        m_player.GetInterfaces().m_pPursuitAI =
            getHandle ? getHandle() : nullptr;
        const auto getAttachableHandle =
            reinterpret_cast<GetInterfaceHandleFn>(
                Rebase(
                    game::address::function::
                        GetAttachableInterfaceHandle));
        m_player.GetInterfaces().m_pAttachable =
            getAttachableHandle
                ? getAttachableHandle()
                : nullptr;
        const auto getPerpetratorHandle =
            reinterpret_cast<GetInterfaceHandleFn>(
                Rebase(
                    game::address::function::
                        GetPerpetratorInterfaceHandle));
        m_player.GetInterfaces().m_pPerpetrator =
            getPerpetratorHandle
                ? getPerpetratorHandle()
                : nullptr;
        if (!m_player.GetInterfaces().m_pPursuitAI ||
            !m_player.GetInterfaces().m_pAttachable ||
            !m_player.GetInterfaces().m_pPerpetrator) {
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
        m_hooks.m_pFindInterfaceTrampoline = trampoline;
        m_hooks.m_pFindInterface =
            reinterpret_cast<FindInterfaceFn>(
                trampoline);

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                target, stolenSize,
                PAGE_EXECUTE_READWRITE,
                &oldProtect)) {
            m_hooks.m_pFindInterface = nullptr;
            m_hooks.m_pFindInterfaceTrampoline = nullptr;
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

        m_hooks.m_bFindInterfaceInstalled = true;
        DebugWrite(
            "player vehicle police-role interface adapters installed");
        return true;
    }


    void WriteRelativeJump(
        std::uint8_t* instruction, const void* destination) {
        cpa::CodePatcher::WriteRelativeJump(instruction, destination);
    }

    bool InstallCopManagerAddVehicleHook() {
        if (m_hooks.m_bCopManagerAddVehicleInstalled) return true;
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

        m_hooks.m_pCopManagerAddVehicleStub = stub;
        m_hooks.m_bCopManagerAddVehicleInstalled = true;
        DebugWrite(
            "AICopManager AddVehicle callsite synchronization installed");
        return true;
    }

    bool InstallCopManagerUpdateHook() {
        if (m_hooks.m_bCopManagerUpdateInstalled) return true;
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
        m_hooks.m_pCopManagerUpdateTrampoline = trampoline;
        m_hooks.m_pCopManagerUpdate =
            reinterpret_cast<CopManagerUpdateFn>(trampoline);

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                target, stolenSize, PAGE_EXECUTE_READWRITE,
                &oldProtect)) {
            m_hooks.m_pCopManagerUpdate = nullptr;
            m_hooks.m_pCopManagerUpdateTrampoline = nullptr;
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

        m_hooks.m_bCopManagerUpdateInstalled = true;
        DebugWrite(
            "late AICopManager pursuit-request broker installed");
        return true;
    }

    bool InstallPursuitSupportRequestHook() {
        if (m_hooks.m_bPursuitSupportRequestInstalled) {
            return true;
        }
        auto** slot = reinterpret_cast<void**>(
            Rebase(game::address::vtable::PursuitInterface) +
            game::slot::PursuitSupportRequest * sizeof(void*));
        void* expected = reinterpret_cast<void*>(
            Rebase(
                game::address::function::
                    GetPursuitSupportRequest));
        if (!IsReadable(slot) || *slot != expected ||
            !IsReadable(
                expected,
                sizeof(
                    kExpectedPursuitSupportRequestPrologue)) ||
            std::memcmp(
                expected,
                kExpectedPursuitSupportRequestPrologue,
                sizeof(
                    kExpectedPursuitSupportRequestPrologue)) != 0) {
            DebugWrite(
                "IPursuit support-request signature mismatch; "
                "native police reinforcement bridge disabled");
            return false;
        }

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                slot, sizeof(void*), PAGE_READWRITE,
                &oldProtect)) {
            return false;
        }
        m_hooks.m_pPursuitSupportRequest =
            reinterpret_cast<PursuitSupportRequestFn>(*slot);
        *slot = reinterpret_cast<void*>(
            &HookPursuitSupportRequest);
        DWORD ignored = 0;
        VirtualProtect(
            slot, sizeof(void*), oldProtect, &ignored);
        FlushInstructionCache(
            GetCurrentProcess(), slot, sizeof(void*));
        m_hooks.m_bPursuitSupportRequestInstalled = true;
        DebugWrite(
            "native IPursuit reinforcement-request bridge installed");
        return true;
    }

    bool InstallSoundAiSyncPursuitHook() {
        if (m_hooks.m_bSoundAiSyncPursuitInstalled) return true;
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

        m_hooks.m_pSoundAiSyncPursuit =
            reinterpret_cast<SoundAiSyncPursuitFn>(
                Rebase(
                    game::address::function::
                        SoundAiSyncPursuit));
        if (!cpa::GameMemory::IsExecutableAddress(
                reinterpret_cast<void*>(
                    m_hooks.m_pSoundAiSyncPursuit))) {
            m_hooks.m_pSoundAiSyncPursuit = nullptr;
            return false;
        }

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                call, callSize,
                PAGE_EXECUTE_READWRITE,
                &oldProtect)) {
            m_hooks.m_pSoundAiSyncPursuit = nullptr;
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

        m_hooks.m_bSoundAiSyncPursuitInstalled = true;
        DebugWrite(
            "native SoundAI police-radio pursuit bridge installed");
        return true;
    }

    bool InstallSoundAiUpdateVoiceActorsHook() {
        if (m_hooks.m_bSoundAiUpdateVoiceActorsInstalled) return true;
        auto* call = reinterpret_cast<std::uint8_t*>(
            Rebase(
                game::address::callsite::
                    SoundAiUpdateVoiceActors));
        constexpr std::size_t callSize =
            sizeof(kExpectedSoundAiUpdateVoiceActorsCall);
        if (!IsReadable(call, callSize) ||
            std::memcmp(
                call,
                kExpectedSoundAiUpdateVoiceActorsCall,
                callSize) != 0) {
            DebugWrite(
                "SoundAI UpdateVoiceActors call mismatch; "
                "selected-offender context bridge disabled");
            return false;
        }

        m_hooks.m_pSoundAiUpdateVoiceActors =
            reinterpret_cast<SoundAiSyncPursuitFn>(
                Rebase(
                    game::address::function::
                        SoundAiUpdateVoiceActors));
        if (!cpa::GameMemory::IsExecutableAddress(
                reinterpret_cast<void*>(
                    m_hooks.m_pSoundAiUpdateVoiceActors))) {
            m_hooks.m_pSoundAiUpdateVoiceActors = nullptr;
            return false;
        }

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                call, callSize,
                PAGE_EXECUTE_READWRITE,
                &oldProtect)) {
            m_hooks.m_pSoundAiUpdateVoiceActors = nullptr;
            return false;
        }
        const std::int32_t displacement =
            static_cast<std::int32_t>(
                reinterpret_cast<std::intptr_t>(
                    &HookSoundAiUpdateVoiceActors) -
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

        m_hooks.m_bSoundAiUpdateVoiceActorsInstalled = true;
        DebugWrite(
            "native SoundAI selected-offender speech context bridge installed");
        return true;
    }

    bool InstallSoundAiUpdatePoliceVehiclesHook() {
        if (m_hooks.m_bSoundAiUpdatePoliceVehiclesInstalled) {
            return true;
        }
        auto* target = reinterpret_cast<std::uint8_t*>(
            Rebase(
                game::address::function::
                    SoundAiUpdatePoliceVehicles));
        constexpr std::size_t stolenSize =
            sizeof(kExpectedSoundAiUpdatePoliceVehiclesPrologue);
        if (!IsReadable(target, stolenSize) ||
            std::memcmp(
                target,
                kExpectedSoundAiUpdatePoliceVehiclesPrologue,
                stolenSize) != 0) {
            DebugWrite(
                "SoundAI police-observation signature mismatch; "
                "PlayerCar pursuit-music input disabled");
            return false;
        }

        auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
            nullptr, stolenSize + 5u,
            MEM_COMMIT | MEM_RESERVE,
            PAGE_EXECUTE_READWRITE));
        if (!trampoline) return false;
        std::memcpy(trampoline, target, stolenSize);
        trampoline[stolenSize] = 0xE9;
        const std::int32_t jumpBack = static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(target + stolenSize) -
            reinterpret_cast<std::intptr_t>(
                trampoline + stolenSize + 5u));
        std::memcpy(
            trampoline + stolenSize + 1u,
            &jumpBack, sizeof(jumpBack));
        m_hooks.m_pSoundAiUpdatePoliceVehiclesTrampoline =
            trampoline;
        m_hooks.m_pSoundAiUpdatePoliceVehicles =
            reinterpret_cast<SoundAiUpdatePoliceVehiclesFn>(
                trampoline);

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                target, stolenSize,
                PAGE_EXECUTE_READWRITE,
                &oldProtect)) {
            m_hooks.m_pSoundAiUpdatePoliceVehicles = nullptr;
            m_hooks.m_pSoundAiUpdatePoliceVehiclesTrampoline = nullptr;
            VirtualFree(trampoline, 0, MEM_RELEASE);
            return false;
        }
        target[0] = 0xE9;
        const std::int32_t jumpToHook = static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(
                &HookSoundAiUpdatePoliceVehicles) -
            reinterpret_cast<std::intptr_t>(target + 5u));
        std::memcpy(
            target + 1u,
            &jumpToHook, sizeof(jumpToHook));
        for (std::size_t index = 5u;
             index < stolenSize; ++index) {
            target[index] = 0x90;
        }
        DWORD ignored = 0;
        VirtualProtect(
            target, stolenSize,
            oldProtect, &ignored);
        FlushInstructionCache(
            GetCurrentProcess(), target, stolenSize);

        m_hooks.m_bSoundAiUpdatePoliceVehiclesInstalled = true;
        DebugWrite(
            "PlayerCar added to native SoundAI police-observation aggregate");
        return true;
    }

    bool InstallRacerBustedUpdateRanksHook() {
        if (m_hooks.m_bRacerBustedUpdateRanksInstalled) return true;

        const auto original =
            Rebase(game::address::function::RaceStatusUpdateRanks);
        const auto* originalCode = reinterpret_cast<const std::uint8_t*>(original);
        if (!cpa::GameMemory::IsExecutableAddress(originalCode) ||
            !IsReadable(originalCode, sizeof(kExpectedRaceStatusUpdateRanksPrologue)) ||
            std::memcmp(originalCode, kExpectedRaceStatusUpdateRanksPrologue,
                sizeof(kExpectedRaceStatusUpdateRanksPrologue)) != 0) {
            DebugWrite("unsupported speed.exe: race rank update mismatch; arrest guard disabled");
            return false;
        }

        const auto address = game::address::callsite::RacerBustedUpdateRanks;
        std::uint8_t replacement[5] = {0xE9};
        const auto displacement = static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(&HookRacerBustedUpdateRanks) -
            static_cast<std::intptr_t>(Rebase(address) + sizeof(replacement)));
        std::memcpy(replacement + 1, &displacement, sizeof(displacement));
        if (!cpa::CodePatcher::Patch(address,
                kExpectedRacerBustedUpdateRanksJump, replacement,
                sizeof(replacement), false)) {
            DebugWrite("racer busted rank update jump mismatch or not writable; arrest guard disabled");
            return false;
        }

        m_hooks.m_bRacerBustedUpdateRanksInstalled = true;
        DebugWrite("racer busted race parameters guard installed");
        return true;
    }

    bool InstallFinalAudioSnapshotHook() {
        if (m_hooks.m_bFinalAudioSnapshotInstalled) return true;
        if (!m_config.m_bSirenEnabled) {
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

        m_hooks.m_pBuildVehicleAudioSnapshot =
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

        m_hooks.m_bFinalAudioSnapshotInstalled = true;
        DebugWrite("final player siren audio snapshot hook installed");
        return true;
    }

    bool InstallSoundControlFlagHook() {
        if (m_hooks.m_bSoundControlFlagInstalled) return true;
        // Also owns HUD visibility on pause, including with sirens disabled.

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
                "pause-transition HUD/siren hook disabled");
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
        m_hooks.m_pSetSoundControlFlagTrampoline = trampoline;
        m_hooks.m_pSetSoundControlFlag =
            reinterpret_cast<SetSoundControlFlagFn>(trampoline);

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                target, stolenSize, PAGE_EXECUTE_READWRITE,
                &oldProtect)) {
            m_hooks.m_pSetSoundControlFlag = nullptr;
            m_hooks.m_pSetSoundControlFlagTrampoline = nullptr;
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

        m_hooks.m_bSoundControlFlagInstalled = true;
        DebugWrite("sound-control pause transition hook installed");
        return true;
    }

    bool InstallCarSfxSirenBindHook() {
        if (m_hooks.m_bCarSfxBindInstalled) return true;
        if (!m_config.m_bSirenEnabled) return true;
        auto** table = reinterpret_cast<void**>(
            Rebase(game::address::vtable::CarSfxSiren));
        auto** slot = table + game::slot::CarSfxBind;
        auto** updateSlot = table + game::slot::CarSfxUpdateSound;
        auto* updateTarget = reinterpret_cast<std::uint8_t*>(
            Rebase(game::address::function::UpdateCarSfxSiren));
        if (!IsReadable(slot) ||
            *slot != reinterpret_cast<void*>(
                         Rebase(game::address::function::BindCarSfxSiren))) {
            DebugWrite(
                "unsupported speed.exe: CARSFX_Siren bind vtable mismatch; "
                "player siren controller activation disabled");
            return false;
        }
        if (!IsReadable(updateSlot) || *updateSlot != updateTarget ||
            !IsReadable(
                updateTarget,
                sizeof(kExpectedUpdateCarSfxSirenPrologue)) ||
            std::memcmp(
                updateTarget,
                kExpectedUpdateCarSfxSirenPrologue,
                sizeof(kExpectedUpdateCarSfxSirenPrologue)) != 0) {
            DebugWrite(
                "unsupported speed.exe: CARSFX_Siren update ABI mismatch; "
                "player siren controller activation disabled");
            return false;
        }
        DWORD oldProtect = 0;
        if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &oldProtect)) {
            DebugWrite("failed to make CARSFX_Siren vtable writable");
            return false;
        }
        m_hooks.m_pCarSfxSirenBind = reinterpret_cast<CarSfxBindFn>(*slot);
        *slot = reinterpret_cast<void*>(&HookCarSfxSirenBind);
        DWORD ignored = 0;
        VirtualProtect(slot, sizeof(void*), oldProtect, &ignored);
        FlushInstructionCache(GetCurrentProcess(), slot, sizeof(void*));
        m_hooks.m_bCarSfxBindInstalled = true;
        DebugWrite("CARSFX_Siren player binding hook installed");
        return true;
    }

    bool InstallCarSfxContainerRecorderHook() {
        if (m_hooks.m_bCarSfxContainerInstalled || !m_config.m_bSirenEnabled) return true;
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
        m_hooks.m_pCarSfxContainerTrampoline = trampoline;
        m_hooks.m_pInitializeCarSfxContainer =
            reinterpret_cast<InitializeCarSfxContainerFn>(trampoline);

        DWORD oldProtect = 0;
        if (!VirtualProtect(
                target, stolenSize, PAGE_EXECUTE_READWRITE, &oldProtect)) {
            m_hooks.m_pInitializeCarSfxContainer = nullptr;
            m_hooks.m_pCarSfxContainerTrampoline = nullptr;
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

        m_hooks.m_bCarSfxContainerInstalled = true;
        DebugWrite("CARSFX completed-container recorder hook installed");
        return true;
    }

    void LoadConfiguration() {
        const cpa::Settings settings = cpa::SettingsLoader::Load();
        m_config.m_bEnabled = settings.general.enabled;
        m_config.m_bRequirePursuitRaces = settings.general.requirePursuitRaces;
        m_config.m_bDebugLog = settings.general.debugLog;
        m_config.m_bIgnoreTrackBarriers = settings.general.ignoreTrackBarriers;
        m_config.m_bShowTargetInfo = settings.general.showTargetInfo;
        m_config.m_bDebugTargetOverlay = settings.general.debugTargetOverlay;
        m_config.m_dwRetargetInterval = settings.general.retargetIntervalMs;

        m_config.m_bSpeedDetectionEnabled = settings.speedDetection.enabled;
        m_config.m_nPursuitKey =
            settings.speedDetection.pursuitKey;
        m_config.m_fSpeedLimit =
            settings.speedDetection.speedLimitMetersPerSecond;
        m_config.m_fDetectionRange = settings.speedDetection.rangeMeters;
        m_config.m_fDetectionFOVCosine = settings.speedDetection.fieldOfViewCosine;
        m_config.m_dwDetectionConfirmation = settings.speedDetection.confirmationMs;
        m_config.m_dwPursuitRequestCooldown =
            settings.speedDetection.requestCooldownMs;
        m_config.m_nNextTargetKey =
            settings.targetSelection.nextTargetKey;
        m_config.m_bRacerHeatEnabled =
            settings.racerHeat.enabled;
        m_config.m_bPoliceFleetEnabled =
            settings.policeFleet.enabled;
        m_config.m_bPoliceCareerMenuEnabled =
            settings.policeCareer.menuEnabled;
        m_config.m_nFreeroamMinimumHeat =
            settings.racerHeat.freeroamMinimumLevel;
        m_config.m_nRaceMinimumHeat =
            settings.racerHeat.raceMinimumLevel;
        m_config.m_nFallbackMaximumHeat =
            settings.racerHeat.fallbackMaximumLevel;
        m_config.m_dwBackupArrivalMs =
            settings.policeBackup.arrivalMs;
        lstrcpynA(
            m_config.m_szBackupFallbackVehicle,
            settings.policeBackup.fallbackVehicle,
            static_cast<int>(
                sizeof(m_config.m_szBackupFallbackVehicle)));
        cpa::SRacerHeatConfiguration heatConfiguration{};
        heatConfiguration.m_bEnabled =
            m_config.m_bRacerHeatEnabled;
        heatConfiguration.m_fFreeroamMinimum =
            static_cast<float>(
                m_config.m_nFreeroamMinimumHeat);
        heatConfiguration.m_fRaceMinimum =
            static_cast<float>(
                m_config.m_nRaceMinimumHeat);
        heatConfiguration.m_fFallbackMaximum =
            static_cast<float>(
                m_config.m_nFallbackMaximumHeat);
        m_racerHeat.Configure(heatConfiguration);

        m_config.m_bSirenEnabled = settings.siren.enabled;
        m_config.m_nSirenOnState = settings.siren.activeState;
        m_config.m_bSirenFollowsGameCarVolume =
            settings.siren.followGameCarVolume;
        // CARSFX_Siren uses -1 as its only inactive mode. Starting at the
        // configured on-state creates a hidden voice before the first pursuit
        // and lets its layered event survive across later activations.
        m_siren.GetState().m_nLiveState = kNativeSirenOff;
        m_config.m_nSirenVolumePercent = settings.siren.volumePercent;
        m_config.m_bBullhornEnabled = settings.bullhorn.enabled;
        m_config.m_fBullhornRange = settings.bullhorn.rangeMeters;
        m_config.m_dwBullhornInitialDelay =
            settings.bullhorn.initialDelayMs;
        m_config.m_dwBullhornRepeatInterval =
            settings.bullhorn.repeatIntervalMs;
        m_pursuit.GetBullhorn().Configure(
            m_config.m_dwBullhornInitialDelay,
            m_config.m_dwBullhornRepeatInterval);
        m_config.m_bReworkPursuitRacesEnabled = settings.reworkPursuitRacesEnabled;
        for (std::size_t index = 0;
             index < settings.abilityKeys.size();
             ++index) {
            m_config.m_abilityKeys[index].configuredKey =
                settings.abilityKeys[index];
        }
    }

    bool ValidateRacerHeatCapability()
    {
        if (!m_config.m_bRacerHeatEnabled)
        {
            return true;
        }
        const auto* setter =
            reinterpret_cast<const std::uint8_t*>(
                Rebase(
                    game::address::function::
                        SetPerpetratorHeat));
        if (!IsReadable(
                setter,
                sizeof(
                    kExpectedSetPerpetratorHeatPrologue)) ||
            std::memcmp(
                setter,
                kExpectedSetPerpetratorHeatPrologue,
                sizeof(
                    kExpectedSetPerpetratorHeatPrologue)) != 0)
        {
            m_config.m_bRacerHeatEnabled = false;
            cpa::SRacerHeatConfiguration configuration{};
            configuration.m_bEnabled = false;
            m_racerHeat.Configure(configuration);
            DebugWrite(
                "unsupported speed.exe: IPerpetrator::SetHeat "
                "signature mismatch; AI racer Heat disabled");
            return false;
        }
        return true;
    }

    DWORD InitializeRuntime() {
        cpa::GameMemory::Initialize(GetModuleHandleA(nullptr));
        LoadConfiguration();
        ValidateRacerHeatCapability();
        DebugWrite(kBuildId);
        if (!m_config.m_bEnabled) {
            DebugWrite("disabled in CopPlayerAlly.ini");
            return 0;
        }
        if (m_config.m_bPoliceCareerMenuEnabled &&
            !m_policeCareerProfile.Install(&LogMessage)) {
            DebugWrite(
                "Police Career native profile persistence could not be installed");
        }
        // FrontB is scheduled during boot. Install the ResourceFile hook
        // before the general gameplay-hook delay so CopPlayerFrontend.lzc can
        // join that exact native phase. Queuing a compressed frontend archive
        // after FrontB has completed leaves it pending in a retired allocator.
        m_lzcResourceLoaderInstalled =
            m_lzcResourceLoader.Install(
                &LogMessage,
                &OnPoliceCareerIconResourceReady);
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
        ValidateRacerHeatCapability();
        DebugWrite("initialization delay complete; configuration reloaded");
        if (!m_config.m_bEnabled) {
            DebugWrite("disabled in CopPlayerAlly.ini");
            return 0;
        }
        InstallCarSfxSirenBindHook();
        InstallCarSfxContainerRecorderHook();
        if (m_config.m_bPoliceCareerMenuEnabled) {
            if (!m_policeCareerMenu.Register(
                    m_mainMenuFramework,
                    m_iconScrollerMenuFramework,
                    m_policeCareerProfile,
                    m_frontendCareer,
                    &LogMessage) ||
                !m_mainMenuFramework.Install(
                    &LogMessage,
                    &EnsurePoliceCareerIconResource) ||
                !m_iconScrollerMenuFramework.Install(
                    &LogMessage)) {
                DebugWrite(
                    "Police Career main-menu entry could not be installed");
            }
        }
        InstallFEPackageStartupHook();
        InstallCarSelectRefreshHook();
        InstallCarSelectNotifyHook();
        if (m_config.m_bPoliceCareerMenuEnabled && m_config.m_bPoliceFleetEnabled &&
            m_hooks.m_bFEPackageStartupInstalled && m_hooks.m_bCarSelectRefreshInstalled &&
            m_hooks.m_bCarSelectNotifyInstalled)
            cpa::nfs::CPoliceGarage::Install(m_policeCareerMenu,
                m_policeCareerProfile, m_frontendCareer, &LogMessage);
        if (!InstallFindInterfaceHook()) return 0;
        if (!InstallCopManagerUpdateHook()) return 0;
        if (!InstallPursuitSupportRequestHook()) return 0;
        if (!InstallCopManagerAddVehicleHook()) return 0;
        InstallSoundAiSyncPursuitHook();
        InstallSoundAiUpdateVoiceActorsHook();
        if (!InstallSoundAiUpdatePoliceVehiclesHook()) return 0;
        DebugWrite(
            "direct PlayerCar native police-pursuit architecture enabled");
        InstallHudPackageLoadHook();
        if (!InstallHudTickHook()) return 0;
        SPolicePlayerCoreCapabilities coreCapabilities{};
        coreCapabilities.m_bFindInterface =
            m_hooks.m_bFindInterfaceInstalled;
        coreCapabilities.m_bCopManagerUpdate =
            m_hooks.m_bCopManagerUpdateInstalled;
        coreCapabilities.m_bCopManagerAddVehicle =
            m_hooks.m_bCopManagerAddVehicleInstalled;
        coreCapabilities.m_bHudTick =
            m_hooks.m_pHudTick != nullptr;
        m_lifecycle.SetCoreCapabilities(
            coreCapabilities);
        if (!m_lifecycle.IsCoreReady()) {
            DebugWrite(
                "core police capability gate rejected partial "
                "PlayerCar integration");
            return 0;
        }
        DebugWrite(
            "core police capability gate ready");
        InstallMinimapTickHook();
        InstallArrestedRacerMinimapHook();
        InstallPoliceMinimapVisibilityHook();
        InstallRacerBustedUpdateRanksHook();
        InstallVehicleForceStopOffHook();
        InstallRacerDriveTaskArrestHook();
        InstallOffRoadPerpetratorGuard();
        InstallFinalAudioSnapshotHook();
        InstallSoundControlFlagHook();
        InstallNotifyRaceFinishedDetour();
        InstallKnockoutRacerDetour();
        m_world.m_bBarrierFilterSupported = cpa::nfs::CPlayerBarrierFilter::IsSupported();
        if (m_config.m_bIgnoreTrackBarriers && !m_world.m_bBarrierFilterSupported) {
            DebugWrite("player collision layout unavailable; track-barrier bypass disabled");
        }
        if (!cpa::nfs::CCameraBarrierFilter::Install(&CameraBarrierFilterEnabled)) {
            DebugWrite("camera collision adapters unavailable; camera barrier filtering disabled");
        }
        InstallSetCopGoalDetour();
        InstallScriptSpawnCopDetour();
        // The stock producer owns MusicFlow::Control. PlayerCar now supplies
        // the native pursuit inputs instead of replacing its output.
        InstallMusicFlowStopInteractiveDetour();
        InstallMusicFlowStartLicensedDetour();
        InstallEaxCopLostVisualHook();
        return 0;
    }

};

}  // namespace

DWORD WINAPI cpa::InitializePlugin(void*) {
    return CCopPlayerAlly::Instance().Initialize();
}
