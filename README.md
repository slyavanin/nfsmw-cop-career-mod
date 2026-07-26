# CopPlayerAlly

`CopPlayerAlly.asi` makes a player driving a `COP*` vehicle an ally of the
police during an active Rework Extras pursuit race.

The plugin maintains a registry of every active AI racer. Police units keep
their native personal pursuit target when it is valid; units aimed at the
police player are reassigned to the least-covered racer, with distance used as
a tie-breaker. This distributes roadblocks and reinforcements across several
racers instead of making them follow the player. An idle patrol with no target
is left idle, so merely seeing the police player does not activate its lights.
Scripted `SpawnCop` requests that use the police player as their origin are
redirected to the focused racer before the game calculates the road-valid
spawn position.

The police player's `IVehicle` is never inserted into the native police roster:
that container transfers AI spawn/render ownership and makes a local
`PlayerCar` disappear. Instead, the manager's new-pursuit branch establishes
the association through the native IPursuit add slot (`0x78`). Its neighboring
slot `0x7C` is the removal path and must not be called while registering the
player. Because `PlayerCar` has no `AICopCar` roster entry, the plugin exposes
one police participant through `IPursuit::GetCopCount` for this pursuit. The
player remains locally owned while the pursuit and its lifetime stay under the
manager's normal task implementation.

The nearest active racer is selected as a stable HUD focus. The focus changes
only after that racer is busted, destroyed, eliminated, finished, or removed.
The stock local-player BUSTED/EVADE meter is hidden in police-player mode
because its native data source always measures the player's car. With
`ShowTargetInfo = 1`, the focused racer's compact row in the stock leaderboard
shows its vehicle, assigned police-unit count, and native chase, evade, or bust
state from that racer's own `IPursuit`. If no racer remains, personal and global
pursuit targets that point at the police player are cleared.
This option defaults to `0` because several Rework HUD layouts already render
the race leaderboard with incompatible row geometry.

With `[SpeedDetection] Enabled = 1`, the police player automatically reports
an AI racer that stays inside the configured view cone and exceeds
`SpeedLimitKph`. The police player's vehicle exposes a native-compatible
`IPursuitAI` interface, and the plugin writes that same player vehicle to the
stock `AICopManager` pursuit-request field. The game's normal manager then
reads the player's pursuit target and creates or joins the pursuit on its own
task tick. The native task association and the pursuit's public cop-count
contract make the player a participating unit without exposing it to the
manager's global AI roster.
Existing pursuits are never recreated, and
when several racers are speeding the nearest detected racer is requested
first. `RangeMeters`, `FieldOfViewDegrees`, `ConfirmationMs`, and
`RequestCooldownMs` tune detection without changing native pursuit ownership.
Racers within 20 metres are detected regardless of view direction.

`DebugTargetOverlay = 1` displays only a short stock screen message in the
form `TARGET N: CAR`; it never writes into the leaderboard. Whenever the focus
changes, `DebugLog = 1` also records the target's simable, pursuit pointer,
assigned/native cop counts, evade percentage, and line-of-sight state in
`SCRIPTS/CopPlayerAlly.log`.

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
resumes. The siren pitch follows the native simulation time scale, including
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

The plugin validates the HUD and player-audio vtables as well as the fallback
cop-goal function signature before patching them.

## Build

Install an i686 MinGW compiler, then run:

```sh
cmake -S . -B build \
  -DCMAKE_TOOLCHAIN_FILE=toolchain-mingw-i686.cmake \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Copy `build/CopPlayerAlly.asi` and `CopPlayerAlly.ini` into the game's
`SCRIPTS` directory.

## Source layout

- `src/nfs` is the supported-executable SDK: addresses, recovered layouts,
  vehicle accessors, `AIPursuit`, and target operations.
- `src/core` contains configuration, logging, memory validation, calling
  conventions, and guarded code-patch helpers.
- `src/pursuit`, `src/audio`, `src/features`, and `src/hooks` contain the
  police-player ABI adapter and feature-specific types or logic.
- `src/plugin.cpp` is the gameplay coordinator; `src/dllmain.cpp` contains
  only the Windows DLL entrypoint.

Build with `CPA_BUILD_LOAD_TEST=ON` to also produce the DLL loading smoke test
and the pure configuration/siren-math regression test.
