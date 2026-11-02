# CopPlayerAlly

Code layers and native interface identities are
documented in [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md).

`CopPlayerAlly.asi` enables the police role whenever the local player drives
a vehicle whose internal name contains `COP`. FREEROAM supports voluntary
speed-enforcement pursuits. Sprint and Circuit events use a dedicated police
objective: arrest every AI racer through the native pursuit system before an
uncaptured racer completes the event.

With the plugin enabled, FREEROAM attempts to maintain up to three AI racers,
including existing racers and cars still loading. The first attempt is 30 seconds
after entering active driving; successful spawns are spaced by 30 seconds.
The stock opponent generator (`61D8E0h`, also called by `InitRacers`) selects
`RandomOpponent` cars using the player's performance. Each generated car receives
native random visual parts and paint. Native `MatchPerformance` selects upgrades
for one of four target ratings (0.15, 0.40, 0.65, 0.90), respecting the model's
available performance; these four bands are the mod's variety policy, separate
from native model selection. Consecutive spawns use different rating bands. Cosmetic
parts do not increase Heat; actual performance ratings feed the racer Heat policy.
Native road navigation tries several positions 90–170 metres along the road.
Candidates must be 80–200 metres away, ahead of the player, unobstructed by world
geometry and clear of other vehicles. Failed road searches, model selection,
customization or construction retry after two seconds, with distinct log reasons.
Visibility is checked again after loading: a generated car whose position
is no longer suitable is retired before its AI starts, and another attempt is queued.
Created racers are protected from native vehicle-cache eviction while roaming.
Started racers retire only after 60 continuous seconds beyond 1 km without a pursuit
or force-stop flags. Generation is suspended in races, loading screens and the pause
menu, and applies to both ordinary and police player cars. Native entry points are
signature gated. The customization and placement changes still require in-game
validation, including replenishment after arrest and delayed vehicle streaming.

The native adapters `nfs::OpponentGenerator`, `nfs::VehicleCustomization` and
`nfs::RacerFactory` own model selection, opaque FE customization storage and
vehicle construction respectively. `VehiclePopulation` retains customization
storage while tracking each generated car through loading, active driving and
retirement. It controls scheduling and placement without creating a temporary
race or fabricating `GRacerInfo` participants.

## Police Career direction

Custom main-menu entries use the reusable native-carousel API documented in
[`docs/MAIN_MENU_FRAMEWORK.md`](docs/MAIN_MENU_FRAMEWORK.md). Police Career is
the first client; additional features register descriptors and callbacks with
the same process-wide framework instead of installing another menu hook.

Variants of an existing native carousel screen use the factory-backed API in
[`docs/ICON_SCROLLER_MENU_FRAMEWORK.md`](docs/ICON_SCROLLER_MENU_FRAMEWORK.md).
It preserves the stock FNG, option ownership and controller animation while
allowing declarative titles, items, actions and dynamic statistics.

Standalone FNG variants use `CFEngScreenFactoryRegistry`. It attaches a
stable custom package record at the game's native FNG parse and screen-create
boundaries, allowing a new package to reuse a shipping C++ screen controller
without renaming or replacing the shipping factory entry.

Police Career is designed as a separate profile and campaign presentation, not
as police-car unlocks added to an ordinary street-racer save. The native
`CurrentBin` remains a hidden compatibility index, while the frontend presents
police ranks, active cases, warrant operations, commendations and a department
motor pool. The complete mode design is in
[`docs/POLICE_CAREER.md`](docs/POLICE_CAREER.md).

Police Career and fleet assignment are core functionality. Fleet assignment
still requires a confirmed Police Career profile and must not touch an ordinary
Career profile. Its motor-pool progression is:

| Career stage | Service assignment |
| --- | --- |
| Blacklist #15-#12 | `COPMIDSIZE` patrol cruiser |
| Blacklist #11-#8 | `COPGTO` state interceptor |
| Blacklist #7-#4 | `COPSPORT` undercover Corvette |
| Blacklist #3-Razor | `COPSPORTHENCH` federal Corvette |

Previously earned vehicles remain in the motor pool, so the progression feels
like an expanding department motor pool rather than four replacement rewards.
The cars are not exposed in the car lot, do not cost career cash, and are not
granted ahead of campaign progress. Existing records are detected by preset
hash, making repeated safehouse visits idempotent.

Before the first assignment, the plugin asks `cFrontendDatabase` to capture
its normal car-stable baseline. It then uses the game's own preset and career
record constructors before the stock garage screen builds its list. The new
cars are therefore visible immediately and participate in the ordinary garage
dirty/save path. If the 25-car career garage or its native record pools cannot
fit the complete pending assignment, the plugin leaves the profile untouched
and records the reason in `SCRIPTS/CopPlayerAlly.log`.

The plugin maintains a registry of every active AI racer. Police units keep
their native personal pursuit target when it is valid; units aimed at the
police player are reassigned to the least-covered racer, with distance used as
a tie-breaker. This distributes roadblocks and reinforcements across several
racers instead of making them follow the player. In FREEROAM an idle patrol
accepts only a current-world racer that has exceeded the configured speed for
the confirmation interval and is within detection range; merely seeing the
police player or ordinary traffic does not activate its lights.
During a police race, AI racers use their native base driving skill without
the player-relative Catch Up additions to driving skill, shortcut skill and
catch-up acceleration. Falling behind in the police car therefore does not
make opponents wait for it. The player remains in the race roster; ordinary
racer-mode catch-up settings are preserved. This requires the validated native
racer method/vtable profile and reports installation failures in the log.
Scripted `SpawnCop` requests that use the police player as their origin are
redirected to the focused racer before the game calculates the road-valid
spawn position.

The police player requests a native vehicle-description report as part of the
opening radio exchange, once per selected target. Model speech attributes and the native
paint-description cache refer to that offender, including generated customization.
A target switch enables another report without restarting the pursuit exchange;
reports wait for sight and completed start setup, retry until the exact
Setup_VehicleReport event is accepted, and stop after arrest or in cooldown.
Description requests precede optional tactic chatter and do not wait for Strategy
focus, an empty speech queue, or the periodic observation delay. Models or paint without native speech support stop retrying with a missing-speech-data diagnostic.
Queue acceptance is logged; audible playback still requires in-game validation.

Arrest reports use the native `Arrest_Arrest` event. The retained arrest outcome
retries delivery from the regular radio update, including after player pursuit
membership ends: native `BUSTED` skips the voice-actor update hook. Once accepted,
the report gets a fresh twelve-second hold while the terminal arrest state prevents
a contradictory lost-suspect report.

Player radio also reports the selected pursuit's native PIT, box, rolling-block
and herd formations. It announces the current formation and its execution when
the native collapse flag becomes active, with speech-queue checks and a five-second
pause between accepted reports. This observes police AI tactics; it does not infer
a player-requested PIT or ram from proximity alone. Target hand-offs and pursuit
teardown clear the report state. Validate formation changes and repeated execution
in-game; a queued report is not proof of audible playback.

Additional police reports use a target-scoped queue and validated EAXCop methods.
Native report observers retain failed PlayerCar requests for backup, positioning,
strategy outcomes, roadblocks, collisions, emergency/disabled units, and suspect
observations. They preserve the original speaker and arguments for other units;
these observers do not manufacture an event that the native caller never raised.
Backup requests and new ground-police participants also feed the player queue from
BackupComponent. A completed target handoff requests PrimaryEngage. Sustained
changes in the visible offender's heading request the native direction report.
A destroyed player vehicle requests UnitDisabled while its pursuit context is live.

Pending reports expire, emergencies precede the opening description, and target/world
changes discard old reports. Formation changes discard stale tactic outcomes.
Cooldown retains the mandatory description for renewed sight while dropping optional
observations. Delivery diagnostics distinguish a busy queue, unavailable context,
unsupported native method, missing speech data, rejection, and exact event acceptance.
See [police radio implementation and validation](docs/POLICE_RADIO.md).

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

`[RacerHeat]` assigns a car-dependent minimum Heat to every tracked AI racer
through that racer's native `IPerpetrator::SetHeat(float)`. The average of the
car's native top-speed, handling and acceleration ratings (each clamped to
0..1) interpolates between the configured minimum and the context's maximum.
For example, with bounds 1..5, ratings averaging 0.25, 0.50 and 0.75 give
minimum Heat 2, 3 and 4. Performance upgrades affect these ratings; cosmetic
parts do not. Identical ratings give identical floors, without random bonuses.
Unavailable ratings fall back to the configured minimum. Existing higher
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

An AI racer that remains inside the
configured view cone and exceeds `SpeedLimitKph` produces the stock HUD
message `SPEEDING ... - H: PURSUE`. Pressing `H` accepts that exact
offender for PlayerCar. AI patrols independently enforce the same confirmed
speed limit without consuming PlayerCar's request slot.

Every active race with a police player uses the arrest objective. Once the
race timer is running, the HUD offers the selected eligible racer as a pursuit
target. Press the pursuit key (`H` by default) to join/start that pursuit.
After a bust, elimination or escape and native participant teardown, starting
another pursuit requires a fresh press; holding the key does not auto-repeat.
Crossing the finish line in the police car does not end the event. PlayerCar's
`IPursuitAI` accepts every native `StartPursuit`, `SetInPursuit`, `EndPursuit`,
and `StartPatrol` transition. Actual distance and field-of-view determine
visibility in both races and FREEROAM, so `AIPursuit` remains solely
responsible for backup, cooldown/search, reacquisition, busted, evaded, and
termination. An evaded but unfinished race opponent may be acquired again by
the next stock pursuit instead of being rewritten to `InitialChase`.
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

After `H` in FREEROAM, a dedicated native `AITarget` owned for the current PlayerCar
session is armed and PlayerCar itself is placed in
`AICopManager::mPursuitRequestVehicle`. This target cannot be rewritten by the
stock player AI between HUD and manager updates. The plugin accepts a new
pursuit only after native `AddVehicle` succeeds, its target still matches the
selected racer, and `IPursuitAI::StartPursuit` confirms PlayerCar as a police
participant. Existing pursuits are reused rather than recreated. With several
racers, the nearest confirmed violation is offered first and the accepted
target remains stable throughout the join.
Racer minimap markers and detection share `TargetingComponent::IsRacerDetected`:
an active, non-destroyed, non-arrested racer is visible when the player or
any active AI police vehicle has an unobstructed native collision ray to it.
There is no separate player FOV/range test or grace period for hidden racers.
Driving ahead of a racer does not lose contact: clear sight behind the police
car contributes to native pursuit sight and resets its unseen-target timer.
`ConfirmationMs` still confirms speeding, and `RequestCooldownMs` spaces
pursuit requests. A pending request is cancelled if shared visibility is lost
before dispatch. `RangeMeters` still limits automatic AI patrol assignment;
the legacy `FieldOfViewDegrees` setting no longer affects detection.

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
ducking, pause, and volume handling. `CPolicePursuitMusic` retains the score
during an explicit target switch without restarting its track. An arrest
releases the score and returns to the next race pursuit prompt. Because a
PlayerCar police unit never receives the stock local-perpetrator music
reference, the adapter leases `AudioManager`'s pursuit-score gate for the
confirmed pursuit in both race and FREE ROAM and releases only its own lease.
Intensity is driven by the shared police visibility observation and is
published through the native `MusicFlow::Control` receiver; the written
`MusicFlow + 0x138` value is read back for diagnostics.

Bullhorn and suspect-maneuver speech uses the registered PlayerCar `EAXCop`.
The bullhorn bridge follows the recovered native order (`Setup_Bullhorn`, then
`AttemptVehicleStop`), while maneuver reports call their stock EAXCop slots
without replacing the current SoundAI pursuit focus.

`CopPlayerHUD.fng` contains a graphical pursuit-target widget: a root group,
local layout group, centered vehicle-name text and a textured separator.
The root follows the live `HUD_SingleRace.fng` pursuit group (`0xAB9C1D4D`);
local offsets, color and scale are authored in the asset. Long localized names
are fitted to the separator width using the native font measurement routine.
The widget is hidden by default, outside an assigned pursuit and on pause entry.
There is no GenericMessage fallback. All object lookups are package-owned and
repeated across updates, without retaining native child pointers.
`DebugLog = 1` records the selected target's pursuit diagnostics.
Press `Y` while driving as police to debug-arrest the current active pursuit
target (race or free roam). Each press arrests at most one target; holding the
key does not repeat. This uses normal arrest rewards and race outcome handling.


Every selected offender is tagged with the police-player world generation and
must remain present in two consecutive FREEROAM component snapshots before a
native pursuit request is allowed. Race and FREEROAM arrests use separate
completion paths, so a post-race bust never writes through stale race
parameters or Rework's race-owned `IRacerBustState`. A FREEROAM arrest uses
the offender branch recovered from `speed.exe`: `IVehicle::ForceStopOn` slot
27 with `ForceStop=1`. The arrested marker survives target-list refreshes and
reasserts the native flag every 500 ms until the vehicle leaves the world;
arrested vehicles are excluded from speeding detection, target switching and
new police assignments.

Reinforcement composition uses the current pursuit target's Heat profile in
police mode. The contingent calculation bypasses the stock two/three-car AI
pursuit cap at its own callsite; it does not change global IsPlayerPursuit
classification or the manager's active-vehicle budget. Vehicle creation,
placement, retry timing, roadblocks and helicopters remain native.

The pursuit board and text overlay display only the native wave countdown
while the selected pursuit is in BackupRequested. Changing targets reads the
other pursuit's state without starting a new timer. Ordinary replenishment can
precede the next wave. No plugin deadline, capacity lease or scripted fallback
spawn is used; legacy PoliceBackup settings are ignored. UNITS reports the
vehicles attached to this pursuit rather than cumulative dispatches.

Reinforcement diagnostics observe the selected pursuit during the native
manager update. CopRequest and mobile-placement hooks call their originals
exactly once; they do not retry or modify spawn decisions. Logs distinguish
request delays, missing models/vehicles, placement rejection, helicopter
requests and observed manager gates. The latter are snapshots, not internal
road-query failure codes. A participant-joined message requires a new active
AI police vehicle in that pursuit, identified by world generation and Simable
serial; selecting an already populated pursuit establishes a baseline only.

In a police race, PlayerCar finish and knockout notifications do not decide
the result. These guards and the arrest objective apply independently of
Rework's pursuit-race switch, including Lap Knockout.
Arresting every opponent wins, regardless of the player's track position. A finished opponent cannot subsequently count as an arrest; once all
opponents are arrested, finished, or disabled, any non-arrest means defeat.
The result screen receives the police outcome instead of the player's lap rank.
After a knockout leaves only one eligible AI racer, that survivor finishes
without waiting for the police player to be eliminated. Knocked-out racers do
not count as arrests, so this resolves the police objective as a defeat.
On either police outcome, PlayerCar receives the native Finished flag: the
script's `AllRacersDone` ignores DNF alone and otherwise keeps the race running
behind the results screen. The published police ranking still records defeat.

With `IgnoreTrackBarriers = 1`, the police player receives the native traffic
collision exclusion bit (`0x40`) after the race timer starts. It is applied to
all police-player races, independently of Rework's
pursuit-race setting. The bit is written to
both RigidBody and WCollider, with the collision cache invalidated through the
native cleanup routine. Race barriers remain visible and solid for racers.
The original bit is restored when the police race mode ends; other mask bits
are preserved. This replaces the previous global barrier removal. The layout
and filtering instructions were checked in the local executable and debugger;
driving through barriers was confirmed in-game.

Camera collision adapters apply the same exclusion while the player filter is
active. They cover the camera collider correction and the camera helpers'
separate world queries. The camera mask is restored after each correction, with
its candidate cache invalidated on both changes. Other world obstacles retain
their native collision behavior. Camera callsites and calling conventions were
checked against the local executable; camera behavior was confirmed in-game
by the developer.

With `[PoliceSiren] Enabled = 1`, the player uses the game's native spatial
police siren mode. `ActiveState` selects the default tone (`0` or `1`); other
values fall back to `1`. Dynamic switching uses only those two ordinary modes,
based on target distance and speed, with a minimum interval of 2.5 seconds.
The final per-frame audio snapshot supplies the selected value to the
player vehicle. Once its CARSFX container is fully initialized, the plugin
adds one siren component to the native component list and asks the game to
assign its fallback mixers. This keeps the voice under native pause, menu,
volume, spatialization, update, and destruction handling. Early insertion
into the component mask remains disabled because this executable has no
corresponding player-specific mixer route.

`FollowGameCarVolume = 1` reads the current car-volume setting from the game's
AudioManager and applies it to the player's siren mixer, including after
returning from the audio options. The added component's fallback mixer does
not supply that routing itself. `Volume` is only an optional isolated
pre-gain when `FollowGameCarVolume = 0`. The game's native sound-control pause
flag mutes the existing voice in the pause menu and restores its pre-gain after
gameplay resumes. The secondary and auxiliary voice controls remain zero.
`SIREN` and `SIREN_BED` are inputs of the native event; the plugin does not
assume that they correspond to particular packed control fields. The siren
pitch follows the native simulation time scale, including smooth transitions
into and out of Speedbreaker.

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
size   = 6029312 bytes
sha256 = 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968
```

This is the installed Rework IV executable in the target game directory. The
plugin validates the GarageMain package entry, HUD, player-audio, and SoundAI
activity vtables as well as the fallback cop-goal function signature before
using them.

## Build

For JetBrains Rider on Linux, see [the Rider setup guide](docs/RIDER.md).
NFSMODSDK is a submodule: after cloning run `git submodule update --init`.

The shared `CMakePresets.json` provides Windows x86 Debug and Release profiles.

Install an i686 MinGW compiler, then run:

```sh
cmake -S . -B build \
  -DCMAKE_TOOLCHAIN_FILE=toolchain-mingw-i686.cmake \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The build also produces the native graphical
`CopPlayerFngEditor.exe`. On Linux/Wine, open an extracted frontend package
with `./tools/fng_editor/run.sh /path/to/package.fng`; see
[`tools/fng_editor/README.md`](tools/fng_editor/README.md) for the supported
object properties and the lossless-save guarantees.

Copy `build/CopPlayerAlly.asi` and `CopPlayerAlly.ini` into the game's
`SCRIPTS` directory, then copy `assets/CopPlayerHUD.lzc` into
`SCRIPTS/CopPlayerAlly/Assets`, beside the mod's `Config` directory.
Copy `assets/PoliceCareerIcon.bin` into `SCRIPTS/CopPlayerAlly/Assets`; it contains the dedicated
native-size 64x64 DXT3 `MAIN_ICON_POLICE_CAREER` texture used by the Police
Career menu option. Its vehicle pixels and 48x48 placement match the shipping
`MAIN_ICON_CAREER`; only the crown is replaced by the police lightbar. Stock
`FrontB.lzc` remains untouched.
Also copy `assets/CopPlayerFrontend.lzc` into `SCRIPTS/CopPlayerAlly/Assets`. It currently
registers the separate `Police_Car_Select.fng` Motor Pool screen; ordinary
Career continues to load the untouched `Car_Select.fng` from `FrontB.lzc`.
The plugin installs its declarative `ResourceFile` registry before the normal
frontend load begins. `CopPlayerFrontend.lzc` is a phase-bound child of
`FrontB.lzc`: it is queued only when the game creates that native archive and
inherits its exact phase and memory class. A late standalone load is rejected,
because entering a retired frontend allocator was the cause of the previous
startup crash. The stock archive remains untouched.

Author the graphical target widget and its archive from the stock HUD:

```sh
python3 tools/build-police-target-hud.py /path/to/GLOBAL/InGameB.lzc --output-dir assets
```

This uses the sibling `nfsmw-speed-exe-disassebly/tools/fngtool.py` parser.
It copies only the required font/white-texture resource declarations and removes
stock scripts. Use this generator instead of the legacy three-text-node builder.
The source and ASI must be deployed together with the generated HUD archive;
asset generation does not install anything. Geometry and pause behavior still
require in-game verification, including 4:3, 16:9 and ultrawide viewports.

`assets/CopPlayerHUD.fng` is the source package. Rebuild its deterministic
JDLZ v2 wrapper with:

```sh
python3 tools/build-police-hud-lzc.py \
  assets/CopPlayerHUD.fng assets/CopPlayerHUD.lzc
```

The Police Motor Pool source is derived from an extracted stock package and
then wrapped in the same deterministic way:

```sh
python3 tools/build-police-car-select.py \
  /tmp/Car_Select.fng assets/Police_Car_Select.fng
python3 tools/build-police-hud-lzc.py \
  assets/Police_Car_Select.fng assets/CopPlayerFrontend.lzc
```

The loader validates every registered archive before entering native code.
The game then performs its normal JDLZ decompression and bChunk dispatch; its
built-in FNG handler registers both `CopPlayerHUD.fng` and
`Police_Car_Select.fng`. See
[`docs/RESOURCE_ARCHIVES.md`](docs/RESOURCE_ARCHIVES.md) for the scheduler
lifecycle and the rules for adding further archives.

## Source layout

- `CCopPlayerAlly` is the high-level game-framework coordinator. Its native
  ABI hooks are static adapters containing no gameplay decisions; they only
  establish update order between the systems below.
- `PoliceFleetProgression` owns the Blacklist-to-service-vehicle ladder;
  `CFrontendCareer` is the main-thread adapter that issues those vehicles
  through the native frontend car database without requiring a new save.
- `PoliceCampaignDirector` owns the declarative Sonny-to-Razor case table and
  converts a finalized police race into an operation, warrant, case closure,
  promotion bin and idempotent Service Point reward.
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
- `GRaceStatusView` and `GRacerInfoView` contain the native race singleton, play mode,
  racer array, lifecycle flags, and `GetRacerGameElement` handle convention.
  Race gameplay no longer reads `GRaceStatus` offsets directly.
- `IPursuitView` and `AITargetView` contain pursuit virtual calls and mutable chase
  state. `CAICopManager` owns the transient pursuit-request contract and
  exposes its native police roster as a deliberately read-only
  `CPoliceVehicleRoster`.
- `ISimableView`, `IVehicleView`, and `IVehicleAIView` are non-owning typed references
  used at gameplay boundaries. They make the Simable/vehicle/AI distinction
  explicit without changing native object ownership or inheritance.
- `CPoliceSiren` owns borrowed CARSFX controller state, mixers, recent
  containers, and audio diagnostics.
- `CPolicePursuitMusic` owns the testable police-operation music lifetime;
  `CInteractiveMusicFlow` is the narrow native adapter that publishes only a
  confirmed pursuit to the stock interactive score.
- `SPoliceConfiguration` and `SPoliceHookState` isolate normalized settings
  and detour ownership. World state belongs to the pursuit, race, backup,
  audio, and HUD components in their corresponding `types` directories.
- The classes in `src/nfs` adapt native interfaces and services to the mod.
  Public compatibility facades have been replaced by typed views; supported-build
  metadata lives in `external/NFSMODSDK/Game.MW05`. Police Career integration lives in `src/career`.
- `CPlayerBarrierFilter::Apply(const ISimableView&)` and `Restore(const ISimableView&)`
  manage the player's barrier exclusion bit on the gameplay thread. Both guard
  native access with the executable profile; `Apply` returns false when the
  profile or live collision objects are unavailable. Pass the current player
  again on restoration so an old world pointer is never dereferenced. Collision
  addresses, slots and layouts live in `external/NFSMODSDK/Game.MW05`, with byte signatures
  in `ExecutableProfile.h`.
- `GameMemory`, `SettingsLoader`, `Logger`, and `CodePatcher` encapsulate
  process memory, configuration, diagnostics, and guarded executable writes.
- `PlayerPursuitAiNativeApi` contains the raw native vtable thunks, while
  `PlayerPursuitAiAdapter` owns their police-player state.
- `src/player`, `src/pursuit`, `src/race`, `src/hud`, `src/audio`, `src/backup`,
  `src/runtime`, and `src/hooks` contain their corresponding systems.
- `src/plugin.cpp` starts `runtime::PoliceRuntime`, which constructs seven
  components: pursuit, targeting, race, backup, audio, HUD, and career.
  Each component owns its domain objects and receives explicit dependencies.
  Implementations live beside their subsystems in `*_component.*` files;
  public enums, data types, and constants have dedicated directories there.
  `GameHookInstaller` owns native hook installation and receives application
  callbacks. `src/dllmain.cpp` contains the Windows DLL entrypoint.

Build with `CPA_BUILD_LOAD_TEST=ON` to also produce the DLL loading smoke test
and core lifecycle regression tests.

Configuration policy and proposed additions: [docs/CONFIGURATION.md](docs/CONFIGURATION.md).

### Police career balance files

Up to 16 named ranks, rank XP thresholds, ten service vehicle models and their required ranks, and XP rewards are configured in
[`Config/PoliceCareer`](Config/PoliceCareer/README.md). Install that directory
as `SCRIPTS/CopPlayerAlly/Config/PoliceCareer` and restart the game after edits.
The shipped values preserve the default balance; missing files use defaults.
