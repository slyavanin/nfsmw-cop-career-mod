# CopPlayer FNG Editor

Native Win32 editor for the raw frontend `.fng` bChunks used by NFS Most
Wanted. It deliberately edits an extracted FNG rather than an entire LZC so a
bad UI experiment cannot corrupt the game's archive.

## Run

From the `CopPlayerAlly` repository:

```bash
./tools/fng_editor/run.sh /tmp/Car_Select.fng
```

The CMake target is `CopPlayerFngEditor`. The resulting executable is
`build-codex/CopPlayerFngEditor.exe` and also runs directly on Windows.

To render stock Image nodes instead of placeholders, extract the read-only
FrontB texture cache once (requires NFSTools GlobalLib 4.2.2):

```bash
GLOBAL_LIB_DLL=/path/to/GlobalLib.dll \
  ./tools/fng_editor/extract-textures.sh
```

`run.sh` auto-detects the local development copy of GlobalLib when available.
The editor loads `build-codex/frontb-textures` automatically; **Текстуры...**
can select any other directory containing `HASH_NAME.dds` files.

`Car_Select.fng` can be extracted from `GLOBAL/FrontB.lzc` with the existing
`tools/inspect-frontb-fng.cs` utility. A modified standalone FNG can be wrapped
into a deterministic LZC with:

```bash
python3 tools/build-police-hud-lzc.py edited-Car_Select.fng Car_Select.lzc
```

The checked-in Police variant is generated without altering the stock
archive:

```bash
python3 tools/build-police-car-select.py \
  /tmp/Car_Select.fng assets/Police_Car_Select.fng
python3 tools/build-police-hud-lzc.py \
  assets/Police_Car_Select.fng assets/CopPlayerFrontend.lzc
```

Loading or replacing that resource is a separate deployment step. Keep the
original `FrontB.lzc`; the editor never changes it directly.

## Editing model

- The object table shows every `FOb` entry and supports text/hash/ID filtering.
- `St` edits UTF-16 text and may grow or shrink. `ObjD`, `FOb`, `Obj`, `FEng`
  and root sizes are recalculated automatically.
- `SH` controls localization. Set it to `0` when a literal `St` value must not
  be replaced by the language database.
- `SA[7]` and `SA[9]` are screen X/Y. `SA[8]` is depth. Parent `Group`
  transforms are accumulated exactly in that order. `SA[14..15]` are image
  width/height, but String and Group use those slots as scale.
- `SA[0..3]` expose RGBA. Alpha `0` hides a visual without deleting it.
- `OP[2]`, `OP[3]`, `Sw` and `Sj` expose object flags, layer, text width and
  alignment without inventing a new format abstraction.
- **Clone** creates a new object from a known-good template with a unique
  object ID and hash. This is the safe way to create FNG elements because its
  unknown scripts and type-specific properties remain intact.
- **Delete** removes the complete object wrapper, including its local scripts.
- **Save** validates the nested sizes and writes a `.bak` beside an overwritten
  file. Unknown chunks and properties are preserved byte-for-byte.

## Scene preview

The Preview renders the selected raw FEng branch in its native centered
640x480 coordinate system. The grey 20-unit grid, stronger 100-unit lines and
fixed 4:3 frame keep positions independent of editor-window size. Static Image
nodes whose object hash matches FrontB use the real DDS pixels. Procedural or
runtime-bound multi-images are rendered as filled FEng colour rectangles;
wireframes are reserved for non-image objects without a renderer. Strings use
`Sw`, `Sj`, colour and scale, and parent Group transforms are applied
recursively. Depth controls paint and hit-test order. Alpha-zero objects remain
visible in dark grey so script-controlled HUD states can still be edited.

Click a visual object to select it. Dragging writes the object's *local*
`SA[7]`/`SA[9]` values, so a child remains attached to its Group just as it
does in the game. Code List, Group and List nodes are non-rendering containers;
selecting one in the table marks its origin in Preview.

The recovered native type table is:

| ID | FEng class |
| --: | --- |
| 1 | Image |
| 2 | String |
| 3 | Model |
| 4 | List |
| 5 | Group |
| 6 | Code List |
| 7 | Movie |
| 8 | Effect |
| 9 | Anim Image |
| 10 | CBV Image |
| 11 | Simple Image |
| 12 | MultiImage |

The Preview is spatially faithful to the raw package, but it remains an editor
renderer: stock TGA pixels, the proprietary game font, runtime scripts,
animations and widescreen-fix transforms are not emulated.
