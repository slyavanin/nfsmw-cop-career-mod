# CopPlayerAlly

`CopPlayerAlly.asi` enables the police role whenever the local player drives
a vehicle whose internal name contains `COP`. FREEROAM supports voluntary
speed-enforcement pursuits. Sprint and Circuit events use a dedicated police
objective: arrest every AI racer through the native pursuit system before an
uncaptured racer completes the event.

The plugin maintains a registry of every active AI racer. Police units keep
their native personal pursuit target when it is valid; units aimed at the
police player are reassigned to the least-covered racer, with distance used as
a tie-breaker. This distributes roadblocks and reinforcements across several
racers instead of making them follow the player. An idle patrol with no target
is left idle, so merely seeing the police player does not activate its lights.
Scripted `SpawnCop` requests that use the police player as their origin are
redirected to the focused racer before the game calculates the road-valid
spawn position.

The police player's own `IVehicle` is deliberately kept out of
`AICopManager::mIVehicleList`. Calling the normal `OnAttached` path transfers
the vehicle into the AI-owned update roster, which hides a local `PlayerCar`
and disables its controls. No invisible vehicle, spawned proxy, or ShadowCop
is created. `PlayerCar` remains the local input, camera, physics, render, and
audio object while its existing `AIVehicleHuman` supplies the vehicle-side
police identity.

`AIPursuit` expects every police vehicle to expose `IPursuitAI`. PlayerCar does
not normally implement that interface, so the plugin exposes `IPursuitAI` and
`IAttachable` sidecars only for PlayerCar's existing COM owner. The attachable
sidecar completes the same bidirectional activity handshake used by an
`AICopCar` and can track both `AIPursuit` and `SoundAI` simultaneously. While
police-player mode is active, PlayerCar's racer-only `IPerpetrator` interface
is hidden so the pursuit cannot classify the local police unit as its target.

When the native manager accepts the request, it adds PlayerCar to the selected
racer's `AIPursuit`. That `AddVehicle` result and the matching
`IPursuitAI::StartPursuit` callback are the authoritative police membership.
The task is deliberately not copied into `AIVehicleHuman::mPursuit`: for a
local `PlayerCar`, the game interprets that field as a pursuit against the
player and enters its racer-only busted/input-lock path. The plugin keeps the
police-side task in a separate session while `AIPursuit` retains PlayerCar in
its native police participant bookkeeping.

`[RacerHeat]` assigns a minimum Heat independently to every tracked AI racer
through that racer's native `IPerpetrator::SetHeat(float)`. Existing higher
Heat is preserved. The setter also refreshes the native pursuit-level and
support profiles, so reinforcement, roadblock, and helicopter policy consume
the same target-specific level. Race mode reads the event's `MaxHeatLevel`;
FREEROAM uses the configured fallback ceiling only for the minimum introduced
by this plugin. The controller calls the setter only for a new target, a
required increase, or a race/FREEROAM transition.

The nearest active racer is selected as a stable HUD focus. The focus changes
only after that racer is busted, destroyed, eliminated, finished, or removed.
The stock local-player BUSTED/EVADE widgets are hidden in police-player mode
because they are offender controls, not a police dashboard. They never receive
the police-side task through PlayerCar's offender-only `GetPursuit` link.
`ShowTargetInfo = 1` displays the offender vehicle and its native
`PURSUED`, `EVADING`, `SEARCH`, or `BUST` state through the stock generic
message widget. It never writes to the leaderboard, which avoids the malformed
standings layout produced by the earlier implementation.

With `[SpeedDetection] Enabled = 1`, an AI racer that remains inside the
configured view cone and exceeds `SpeedLimitKph` produces the stock HUD
message `SPEEDING ... - PRESS ENTER`. Pressing ENTER accepts that exact
offender; pursuit creation is never automatic.

Sprint and Circuit are explicit police operations, so they do not use the
FREEROAM speeding prompt. Once the event is actively racing, PlayerCar joins
the nearest remaining offender's native `AIPursuit` automatically. After a
bust and its terminal radio exchange, PlayerCar detaches and joins the next
offender. Crossing the finish line in the police car does not end the event.
While the event remains active, an unfinished racer is held in native
`InitialChase` even outside line of sight: the pursuit cannot enter
cooldown/search or complete as evaded. Only crossing the finish line removes
that racer as escaped. FREEROAM retains the stock cooldown/search behavior.
When every opponent has `GRacerInfo::mBusted`, the plugin calls the stock
`Game_NotifyRaceFinished` path for PlayerCar, preserving native timers,
standings, rewards, and the post-race flow. An opponent that finishes or
becomes disabled is removed from the pursuit roster immediately. The police
objective continues for the remaining racers and resolves as a loss after no
arrestable opponent remains.

While PlayerCar is attached to a pursuit, `TAB` cycles to the next eligible
offender. The key is configurable through
`[TargetSelection] NextTargetKey`. In FREEROAM the selector includes only
racers already owned by a live native police pursuit. During a supported
police race it includes every remaining racer who has not finished or been
arrested. Switching removes PlayerCar from the old `AIPursuit` and submits it
to the selected racer's pursuit through the stock police request broker. The
old pursuit and any remaining AI units continue independently, while
PlayerCar's lights, siren, minimap presentation, HUD focus, and radio context
move to the new target.

After ENTER, a dedicated native `AITarget` owned for the current PlayerCar
session is armed and PlayerCar itself is placed in
`AICopManager::mPursuitRequestVehicle`. This target cannot be rewritten by the
stock player AI between HUD and manager updates. The plugin accepts a new
pursuit only after native `AddVehicle` succeeds, its target still matches the
selected racer, and `IPursuitAI::StartPursuit` confirms PlayerCar as a police
participant. Existing pursuits are reused rather than recreated. With several
racers, the nearest confirmed violation is offered first and the accepted
target remains stable throughout the join.
`RangeMeters`, `FieldOfViewDegrees`, `ConfirmationMs`, and
`RequestCooldownMs` tune detection. Racers within 20 metres are detected
regardless of view direction.

The active police-player session reads pursuit sight/cooldown state directly
from the offender's native task, without exposing that task to LocalPlayer's
racer transition. PlayerCar is registered separately with the manager-owned
`SoundAI` activity for the lifetime of the active police driving session. This
creates the normal police voice actor without calling
`AICopManager::OnAttached` or inserting PlayerCar into its AI-owned vehicle
roster. The speech registration remains stable through patrol, pursuit,
cooldown, and pause, and is removed on car replacement, STANDINGS, world
unload, or police-mode exit. The plugin does not broadcast synthetic global
player-enter-pursuit messages.

The pursuit score uses the stock interactive `MusicFlow`, not an additional
audio stream. After native `AIPursuit::AddVehicle` confirms PlayerCar as a
police participant, `CInteractiveMusicFlow` publishes the selected AI-racer
pursuit through the `SoundAI` context already read by the game's music state
machine. Ordinary race music is therefore left untouched during
`JoinPending`, then the game performs its own pursuit stem transition,
ducking, pause, and volume handling. `CPolicePursuitMusic` retains the
operation between targets in Sprint/Circuit without reactivating a completed
pursuit; target switching does not create a second music channel.

The actionable speeding prompt has priority over `DebugTargetOverlay`.
Target identity, Heat, dispatch, pursuit, arrest and police-race state are
rendered through the three named text nodes in `CopPlayerHUD.fng`. The plugin
loads that package immediately after the stock `HUD_SingleRace.fng` load in
the HUD constructor, using the stock overlay category `0x68`. It never loads an FNG
from inside a HUD tick. The controller updates the nodes directly, without
starting `GenericMessage` animations or refreshing an expiry timer, and
reacquires them after every HUD-package transition. If the asset is absent,
the old persistent
GenericMessage anchor remains available as a logged fallback. The leaderboard
is never used. Whenever the focus changes,
`DebugLog = 1` also records the target's simable, pursuit pointer,
assigned/native cop counts, remaining cooldown seconds, and line-of-sight
state in `SCRIPTS/CopPlayerAlly.log`.

With `IgnoreTrackBarriers = 1`, the game's loaded race barriers are suppressed
when police-player mode begins and restored when it ends. This does not enable
general no-collision: vehicles, traffic, scenery, and ordinary world geometry
remain solid.

With `[PoliceSiren] Enabled = 1`, the player uses the game's native spatial
police siren mode. `ActiveState` selects the native audio-state value from `0`
through `3`. The final per-frame audio snapshot supplies that value to the
player vehicle. Once its CARSFX container is fully initialized, the plugin
adds one siren component to the native component list and asks the game to
assign its fallback mixers. This keeps the voice under native pause, menu,
volume, spatialization, update, and destruction handling. Early insertion
into the component mask remains disabled because this executable has no
corresponding player-specific mixer route.

`Volume` in `[PoliceSiren]` controls only the player's siren from `0` to
`100` percent. The game's native sound-control pause flag mutes the existing
voice in the pause menu and restores the configured volume after gameplay
resumes. Volume is applied to the primary CARSFX voice control supplied by the
player vehicle's fallback mixer route. The secondary and auxiliary voice
controls remain zero. `SIREN` and `SIREN_BED` are inputs of the native event;
the plugin does not assume that they correspond to particular packed control
fields. The siren pitch follows the native simulation time scale, including
the smooth transitions into and out of Speedbreaker.

Police ability keys are configurable in `CopPlayerAlly.ini`. Defaults:

```text
1 = helicopter
2 = roadblock
3 = spike strip
4 = air munitions
```

CopPlayerAlly patches the four virtual-key operands in Rework Extras after its
protected code has unpacked. It does not synthesize keyboard input, so the
original support-action handling, cooldowns, and held-key checks remain intact.

Key values may be a single letter/digit, `F1` through `F24`, `NUMPAD0` through
`NUMPAD9`, `SPACE`, `SHIFT`, `CTRL`, `ALT`, a decimal virtual-key code, or a
hexadecimal code such as `0x31`.

## Supported executable

```text
speed.exe
size   = 6025216 bytes
sha256 = ac17d1977c4f3bf08b816dec7feb1cad8da4ea28c4f48fe774eccf106ab5528c
```

The plugin validates the HUD, player-audio, and SoundAI activity vtables as
well as the fallback cop-goal function signature before using them.

## Build

Install an i686 MinGW compiler, then run:

```sh
cmake -S . -B build \
  -DCMAKE_TOOLCHAIN_FILE=toolchain-mingw-i686.cmake \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Copy `build/CopPlayerAlly.asi` and `CopPlayerAlly.ini` into the game's
`SCRIPTS` directory. `CopPlayerHUD.fng` must also be present in the game's
`GLOBAL/InGameB.lzc` container. The source asset is kept at
`assets/CopPlayerHUD.fng`; the registry's `append-fng.py` tool produces a
validated new container without editing its input in place.

## Source layout

- `CCopPlayerAlly` is the high-level game-framework coordinator. Its native
  ABI hooks are static adapters containing no gameplay decisions; they only
  establish update order between the systems below.
- `CPolicePlayer` owns PlayerCar identity, native sidecar interfaces, police
  lights, and SoundAI registration state without taking ownership of game
  objects.
- `CPolicePursuit` owns offender selection, native pursuit registration,
  dispatch/radio/bullhorn controllers, and the active target registry.
- `CPoliceRace` owns Sprint/Circuit objective rules and the event-scoped
  finish-line roster. A finished racer cannot leak into the next event.
- `CPoliceHUD` is the only class that mutates stock pursuit widgets and the
  local minimap presentation. It receives resolved state and makes no gameplay
  decisions.
- `CHudMinimap` is a non-owning object wrapper over the native minimap
  instance. It validates the recovered layout and exposes PlayerCar markers,
  the stock color cycle, and patrol/pursuit marker states without leaking a
  raw `void*` into gameplay code.
- `CHudWidgetArray` owns typed access to `CHudPursuitBoard`,
  `CHudGenericMessage`, `CHudBustedMeter`, and `CHudGetAwayMeter`.
  `CFEngPackage` resolves named nodes from the police HUD package loaded next
  to the stock race HUD, while `CFEText` updates text, placement, and
  visibility without
  entering the transient generic-message state machine. Each wrapper
  validates native objects before invoking recovered stock methods.
- `CRaceStatus` and `CRacerInfo` contain the native race singleton, play mode,
  racer array, lifecycle flags, and `GetRacerGameElement` handle convention.
  Race gameplay no longer reads `GRaceStatus` offsets directly.
- `CAIPursuit` and `CAITarget` contain pursuit virtual calls and mutable chase
  state. `CAICopManager` owns the transient pursuit-request contract and
  exposes its native police roster as a deliberately read-only
  `CPoliceVehicleRoster`.
- `CSimable`, `CIVehicle`, and `CAIVehicle` are non-owning typed references
  used at gameplay boundaries. They make the Simable/vehicle/AI distinction
  explicit without changing native object ownership or inheritance.
- `CPoliceSiren` owns borrowed CARSFX controller state, mixers, recent
  containers, and audio diagnostics.
- `CPolicePursuitMusic` owns the testable police-operation music lifetime;
  `CInteractiveMusicFlow` is the narrow native adapter that publishes only a
  confirmed pursuit to the stock interactive score.
- `SPoliceConfiguration`, `SPoliceHookState`, and `SPoliceWorld` isolate
  normalized settings, detour ownership, and cross-hook world lifetime.
- The classes in `src/nfs` form the supported-executable SDK over recovered
  addresses and layouts. Compatibility facades remain only for call sites
  that have not yet crossed a subsystem boundary; new subsystem APIs use
  typed native views.
- `GameMemory`, `SettingsLoader`, `Logger`, and `CodePatcher` encapsulate
  process memory, configuration, diagnostics, and guarded executable writes.
- `PlayerPursuitAiNativeApi` contains the raw native vtable thunks, while
  `PlayerPursuitAiAdapter` owns their police-player state.
- `src/player`, `src/pursuit`, `src/race`, `src/hud`, `src/audio`,
  `src/runtime`, and `src/hooks` contain their corresponding systems.
- `src/plugin.cpp` implements only cross-system orchestration and hook setup;
  `src/dllmain.cpp` contains only the Windows DLL entrypoint.

Build with `CPA_BUILD_LOAD_TEST=ON` to also produce the DLL loading smoke test
and core lifecycle regression tests.
