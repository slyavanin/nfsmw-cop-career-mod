# CopPlayerAlly

`CopPlayerAlly.asi` makes a player driving a `COP*` vehicle an ally of the
police during an active Rework Extras pursuit race.

The plugin selects the nearest active AI racer as a stable pursuit focus and
assigns that same target to the global pursuit controller, the HUD, and every
police AI vehicle. With several racers, the focus does not jump back and forth:
it changes only after the current racer is busted, destroyed, eliminated,
finished, or removed. If no racer remains, a pursuit target that points at the
police player is cleared.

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
