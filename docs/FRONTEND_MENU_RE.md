# Frontend / menu reverse-engineering map

This map is specific to the `speed.exe` shipped with the installed game:

- SHA-256: `325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968`
- PE32/i386 preferred image base: `0x00400000`
- entry point: `0x007C4040`
- `.text`: `0x00401000`, `.rdata`: `0x00890000`, `.data`: `0x008EA000`
- live Wine mapping observed on 2026-08-01: `speed.exe` begins at
  `0x00400000` (no runtime delta)

Addresses below are preferred-image addresses. The plugin must still pass them
through `GameMemory::Rebase()` and verify executable bytes before installing a
hook. The current Wine process also loads NFSMWUnlimiter and NFSMWExtraOptions,
so a live entry point may already be detoured even when the on-disk EXE matches.

## Confidence notation

- **Verified**: instruction bytes and local cross-references were checked in
  this exact executable.
- **Inferred**: ABI/name follows local callers and callees, but some argument
  semantics remain unnamed.
- **Corroborated**: an open-source MW mod uses the same address/ABI; this is
  supporting evidence, not a substitute for local byte checks.

## Complete control surface

The following layers are sufficient to control a frontend without replacing
the renderer:

1. Resolve an active `.fng` package and its `FEObject` nodes.
2. Change node visibility, text/language hash, position, size, colour, texture
   and Z rotation through native FEng functions.
3. Receive or queue FEng messages.
4. Push, switch and pop screens through the native screen stack.
5. Add native `IconOption` models to an `IconScrollerMenu`.
6. Replace a package's screen factory through the stock 178-record factory
   registry.

The first Police Career menu implementation should use layers 3-5. Replacing
the complete `MainMenu.fng` package or polling keyboard state is unnecessary.

## Hash algorithm and messages

`bStringHash` at `0x00460BF0` is case-sensitive and starts with
`0xFFFFFFFF`:

```text
hash = 0xFFFFFFFF
for byte in string:
    hash = (hash * 33 + unsigned(byte)) & 0xFFFFFFFF
```

Verified message hashes used by menu controls:

| Hash | Meaning |
| --- | --- |
| `0x0C407210` | `BUTTON_PRESSED` |
| `0x406415E3` | `PAD_ACCEPT` |
| `0x911AB364` | `PAD_BACK` |
| `0x72619778` | `PAD_UP` |
| `0x9120409E` | `PAD_LEFT` |
| `0xB5971BF1` | `PAD_RIGHT` |
| `0xC519BFC4` | `PAD_BUTTON5` |
| `0xE1FDE1D1` | `EXIT_COMPLETE` (the literal string is present in the EXE) |

## Globals and registries

| Address | Type / meaning | Confidence |
| --- | --- | --- |
| `0x0091CADC` | `cFEng*` wrapper; its first field is the native UI root | Verified |
| `0x0091CAE0` | frontend transition context; package at `+0x0C`, payload at `+0x10/+0x14` | Verified |
| `0x0091CF90` | `cFrontendDatabase*` | Verified |
| `*0x0091CF90 + 0x10` | player-zero `UserProfile*` | Verified |
| `*0x0091CF90 + 0x12C` | stock main-menu mode bit mask | Verified |
| `*0x0091CF90 + 0x19C` | active frontend screen count | Verified |
| `0x0091CFC0..0x0091D218` | 12-byte per-package input-state records | Verified |
| `0x008F4320..0x008F48B0` | 178 `{name, factory}` records, stride 8 | Verified |

An input-state record is `{uint32 packageHash; uint8 lastButton; pad[3];
uint32 modeSnapshot;}`. `0x00571E80` reads `lastButton` and `0x00571EB0`
writes/creates the record. In particular, `0x00571EB0` is **not** an asset or
screen loader.

`0x00571F30` has the effective cdecl ABI:

```cpp
using ScreenFactory = void* (__cdecl*)(void* screenConstructorData);
void __cdecl RegisterFEngScreenFactory(
    const char* packageName, ScreenFactory factory);
```

It compares the package name case-insensitively and replaces the factory field
of every matching record.

## FEObject

`FEObject` construction at `0x005BC050` and traversal/visibility functions
give this verified 32-bit base layout (`sizeof(FEObject) == 0x5C`):

| Offset | Field |
| --- | --- |
| `+0x00` | vtable (`0x008A2DF0` for the base object) |
| `+0x04` | intrusive next pointer |
| `+0x08` | intrusive previous pointer |
| `+0x0C` | monotonically assigned GUID |
| `+0x10` | name hash |
| `+0x14` | allocated name string |
| `+0x18` | object type (`2` text, `5` group) |
| `+0x1C` | flags; bit 0 means hidden |
| `+0x20` | resource/render-context index (16-bit value used here) |
| `+0x24` | resource handle |
| `+0x28` | user parameter |
| `+0x2C` | instantiated render-state/data pointer |
| `+0x30` | data size / resource discriminator |
| `+0x34` | response-list header (16 bytes) |
| `+0x44` | script-list header (16 bytes) |
| `+0x54` | current script pointer |
| `+0x58` | cached state/pointer |

For a type-5 group, `+0x60` is the child count and `+0x64` the first child;
siblings advance through child `+0x04`. `Show` and `Hide` recurse through this
tree, so they are preferable to writing flag bit 0 by hand.

### Object primitives

| Address | Effective operation | Confidence |
| --- | --- | --- |
| `0x00524850` | `FEngFindObject(packageName, objectHash)` | Verified |
| `0x005251A0` | find image object | Verified |
| `0x005251E0` | find text object | Verified |
| `0x00514C70` | hide object subtree | Verified |
| `0x00514CC0` | show object subtree | Verified |
| `0x00514E20` | set Z rotation | Verified |
| `0x00514FD0` | get top-left | Verified |
| `0x00524CC0` | set top-left | Verified |
| `0x00524EE0` | get centre | Verified |
| `0x00525050` | set centre | Verified |
| `0x00515520` | get size | Verified |
| `0x005155E0` | set size | Verified |
| `0x005157E0` | set colour | Verified |
| `0x00515B90` | set texture hash | Verified |
| `0x00515BB0` | set button texture | Verified |
| `0x00515C00` | set language hash on an object | Verified |
| `0x00525220` | set language hash by package/object hash | Verified |
| `0x005252D0` | formatted text by package/object hash | Verified |
| `0x005253B0` | formatted text on a resolved text object | Verified |
| `0x005B8550` | `FEPackage::FindObjectByHash` | Verified |
| `0x005BC4D0` | `FEPackage::Startup` | Verified |

The render-state pointer at `FEObject+0x2C` contains centre X/Y at
`+0x1C/+0x20` and scale X/Y at `+0x38/+0x3C`. Those offsets are useful for
inspection; mutations should use the native primitives so group transforms
and dirty flags remain coherent.

## Message and screen-stack ABI

All functions in this section are `__thiscall` on the object stored at
`*0x0091CADC`:

```cpp
void QueuePackageMessage(
    uint32_t message, const char* packageName, uint32_t objectOrParam);
// 0x00516C90

void PushScreen(
    const char* packageName, uint32_t arg1, uint32_t arg2, bool inGame);
// 0x005257F0

void SwitchScreen(
    const char* packageName, uint32_t arg1, uint32_t arg2, bool inGame);
// 0x00525940

void PopScreens(int count);
// 0x005258B0
```

`0x00516990`, historically called `FEngLoadPackage` in this project, is more
precisely `PushNoControlPackage(packageName, priority)`. It calls the native
package push with its third argument fixed to zero. `0x005169B0` removes a
named package.

## Screen classes

The common screen constructor at `0x00586290` produces this base prefix:

| Offset | Field |
| --- | --- |
| `+0x00` | screen vtable |
| `+0x04` | active byte (initially 1) |
| `+0x0C` | screen mode byte |
| `+0x10` | package-name pointer |
| `+0x14..+0x1C` | three constructor payload words |
| `+0x20` | state byte |
| `+0x24` | state dword |
| `+0x28` | state byte |

The common notification ABI is:

```cpp
void __thiscall Notify(
    uint32_t message, FEObject* object, uint32_t param1, uint32_t param2);
```

The five-entry vtable shared by simple icon-scroller screens is:

| Slot | Meaning |
| --- | --- |
| 0 | deleting destructor |
| 1 | `Notify` / message handler |
| 2 | common filter/translation (`0x00573810`) |
| 3 | refresh/current-selection (`0x00573870`) |
| 4 | screen-specific setup/refresh |

`IconScrollerMenu` is built by `0x0059BC40`, uses vtable `0x0089E4AC`, and
owns its scroller/controller subobject at `+0x2C`. Deferred notification data
is stored at `+0x138/+0x13C/+0x140/+0x144`.

## IconOption

Stock `IconOption` objects are allocated at `0x4C` bytes and constructed by:

```cpp
IconOption* __thiscall ConstructIconOption(
    uint32_t iconTextureHash,
    uint32_t labelLanguageHash,
    uint32_t auxiliaryHash);
// 0x00586FA0
```

Key fields:

| Offset | Field |
| --- | --- |
| `+0x00` | two-entry vtable |
| `+0x0C` | icon texture hash |
| `+0x10` | bound FE image/button object |
| `+0x14` | carousel position |
| `+0x18` | package-name pointer once bound |
| `+0x24/+0x28` | source width / height consumed by the carousel animator |
| `+0x2C` | label language hash |
| `+0x30` | auxiliary hash |
| `+0x34..+0x40` | four float presentation values, initially 1.0 |
| `+0x44` | enabled byte, initially 1 |
| `+0x45` | locked/special byte |
| `+0x46` | special icon byte |
| `+0x48` | auxiliary pointer/value |

The vtable is `{deletingDestructor, React}`. `React` has this effective ABI
and returns after popping 20 bytes:

```cpp
uint32_t __thiscall React(
    const char* packageName,
    uint32_t message,
    FEObject* object,
    uint32_t param1,
    uint32_t param2);
```

`IconScrollerMenu::AddOption` is `0x00573960`; `SetInitialOption` is
`0x0050E7F0`; `IconOption::BindObject` is `0x00573270`.

### Stationary carousel styles

The item animation routine is `0x005736D0..0x00573807`. Its final size path
loads the source width/height from `IconOption+0x24/+0x28` and calls
`FEngSetObjectSize` at `0x005155E0` from `0x005737E5`. Values sampled while
the selection is moving are interpolation results and must not be reused as
distance styles.

WineDbg inspection of the call path, followed by 120 stationary frontend
refreshes and direct reads of the stock neighbours' `FEObject+0x2C` render
states, produced these exact styles:

| Mode | IEEE-754 size bits | Size | Alpha |
| --- | --- | --- | --- |
| selected | `0x42800000` | `64.0` | `0xFF` |
| near | `0x4229B101` | `42.422855377197266` | `0xA9` |
| far | `0x41A6C406` | `20.845714569091797` | `0x53` |

The stock menu has no fourth visual scale beyond `far`: after the two stock
neighbours the intrusive option list reaches its boundary model. Police
Career is inserted immediately before that boundary and can therefore be
three list steps away from the selected Internet item. That third step is
outside the stock viewport and must be hidden, not assigned another scale.
Because Police Career borrows the boundary's renderer-owned image, its two
visible centres are derived by mirroring the stock option at the same
distance across the selected option. This removes the boundary image's
positional offset without hard-coding screen coordinates.

During a selection change the values in those stock render states are the
native interpolation output. Police Career copies the live size, alpha and
mirrored centre for its near/far states instead of repeatedly writing the
stationary endpoints. The only state without a distinct stock template is
Police Career itself while selected; its final transition uses a 320 ms
time-based smoothstep, so duplicate refresh/tick callbacks cannot accelerate
the animation.

## UIMain

The registry record for `MainMenu.fng` is the first record at `0x008F4320`.

| Item | Address / value |
| --- | --- |
| factory | `0x00570600` |
| allocation size | `0x14C` |
| constructor | `0x0054FC90` |
| vtable | `0x0089EAD4` |
| `Notify` | `0x00559FC0` |
| build-options method | `0x00544E50` |
| final class byte | `+0x148` |

The `UIMain` vtable is:

```text
[0] 0x0054FD30  deleting destructor
[1] 0x00559FC0  Notify
[2] 0x00573810  common filter
[3] 0x00573870  selection refresh
[4] 0x00544E50  BuildOptions
```

`BuildOptions` clears `cFrontendDatabase+0x12C`, allocates each option, calls
`ConstructIconOption`, replaces the option vtable with a small derived class,
and calls `IconScrollerMenu::AddOption`. The eight option subclasses are:

| Option vtable | Destructor | React | Mode action on `BUTTON_PRESSED` | Native destination |
| --- | --- | --- | --- | --- |
| `0x0089C1EC` | `0x005289A0` | `0x0051AC80` | `0x001` or `0x100` | `MainMenu_Sub.fng` |
| `0x0089C1F4` | `0x00528A70` | `0x005289D0` | `0x002` | `ChallengeSeries.fng` |
| `0x0089C1FC` | `0x00528AA0` | `0x0051AD20` | `0x004` | `MainMenu_Sub.fng` |
| `0x0089C204` | `0x00528AD0` | `0x0051AD70` | `0x040` | `UI_PC_LAN_ServerSelect.fng` |
| `0x0089C20C` | `0x00528B00` | `0x0051ADE0` | `0x008` | memory-card flow |
| `0x0089C214` | `0x00528B30` | `0x0051AE50` | `0x020` | `MyCarsManager.fng` |
| `0x0089C21C` | `0x00528B60` | `0x0051AEA0` | `0x080` | `MC_ProfileManager.fng` |
| `0x0089C224` | `0x00528B90` | `0x0051AEF0` | `0x010` | `MainMenu_Sub.fng` |

All bits through `0x100` are therefore stock-owned. Police Career must not
claim an apparently unused bit inside `cFrontendDatabase+0x12C`.

The constructor calls `BuildOptions` directly at `0x0054FD11`; this is not a
virtual dispatch through vtable slot 4. After the last stock `AddOption`, both
branches converge at `0x005451DC`. `BuildOptions` then calls
`GetFEngPackageLastButton` at `0x005451F3`, passes its result to controller
vtable slot `+0x40` at `0x00545228`, refreshes the screen, and returns. The
controller call is the native carousel finalization boundary: options present
before it receive the stock link order, positions, three distance styles,
alpha states, timing and transition direction.

## Factory records relevant to Police Career

| Registry record | Package | Factory | Allocation / constructor |
| --- | --- | --- | --- |
| `0x008F4320` | `MainMenu.fng` | `0x00570600` | `0x14C / 0x0054FC90` |
| `0x008F4328` | `MainMenu_Sub.fng` | `0x00570660` | branch-selected |
| `0x008F43D8` | Engage-event dialog | `0x0059AB20` | not yet named |
| `0x008F43E0` | `SafehouseRaceSheet.fng` | `0x00570F00` | `0x1BC / 0x0055A760` |
| `0x008F43E8` | race-sheet OPM variant | `0x00570F00` | same class |
| `0x008F43F0` | Safehouse reputation overview | `0x00571320` | `0x190 / 0x00561130` |
| `0x008F4450` | Safehouse rival challenge | `0x00571380` | `0x80 / 0x00561260` |
| `0x008F4458` | Safehouse rival biography | `0x005713E0` | `0x74 / 0x00561320` |
| `0x008F4460` | Safehouse milestones | `0x00571440` | `0xEC / 0x0055A9A0` |
| `0x008F4468` | Safehouse region unlock | `0x005714A0` | `0x70 / 0x0055B020` |
| `0x008F4470` | Safehouse bounty | `0x00571500` | `0x170 / 0x0055ACA0` |
| `0x008F4478` | Safehouse markers | `0x00571560` | `0xBC / 0x007B9A80` |
| `0x008F45C8` | `GarageMain.fng` | `0x007BF180` | `0x8C / 0x007BEED0` |

## Career submenu construction

`MainMenu_Sub.fng` is not one fixed class. Its factory at `0x00570660` reads
`cFrontendDatabase+0x12C` and selects a constructor for the active main-menu
mode. Mode `0x001` allocates `0x148` bytes and calls `0x00549280`; that
constructor builds the ordinary Career `IconScrollerMenu` through
`0x00532220`.

The three unconditional Career options constructed there are:

| Order | Icon BINKEY | Label BINKEY | Option vtable | React | Meaning |
| --- | --- | --- | --- | --- | --- |
| 0 | `0x12BB5EA2` | `0x01BD185C` | `0x0089C428` | `0x0051FF10` | Continue Career |
| 1 | `0x2C14AC23` | `0x80B9FF9B` | `0x0089C440` | `0x00532150` | New Career |
| 2 | `0xC6A1A6E0` | `0x00D5F627` | `0x0089C430` | `0x00532080` | Load Career |

The names are misleading when reused for Police Career. Direct disassembly
shows that `0x00532150` stores `UserProfile+0xB0` and switches to
`SafehouseReputationOverview.fng`, entering the racer new-career pipeline.
`0x00532080` directly switches to `Car_Select.fng`; it is not a general native
profile loader. The Police variant therefore consumes New before that racer
handler, resets only its sidecar branch, and invokes the native Car Select
handler at `0x00532080`. The third option keeps that same native handler and is presented as
**Motor Pool**, matching its real `Car_Select.fng` destination. None of these
service actions enters `MC_ProfileManager.fng`.

The main-menu Career React at `0x0051AC80` only sets mode `0x001/0x100`.
`UIMain::Notify` at `0x00559FC0` performs the actual screen change after the
native exit transition. Police intent must be armed before calling Career
React; directly switching `MainMenu_Sub.fng` afterwards creates two screens
and explains the observed Career menu followed by a delayed Police menu.

`0x00532220` then calls the controller's `+0x40` finalizer, assigns the two
title nodes (`0x03C458C1`, `0xB5C74226`) and writes the stock profile summary
to `CAREER_DATA`, `BOUNTY_DATA` and `CASH_DATA`. This makes the completed
native screen the correct interception boundary for a Police menu variant:
the option identities and data nodes can be replaced after construction while
the native controller, actions and save/profile transitions remain intact.

The reusable implementation is
[`ICON_SCROLLER_MENU_FRAMEWORK.md`](ICON_SCROLLER_MENU_FRAMEWORK.md).

## Police `Police_Car_Select.fng` presentation

The selected-car presentation routine begins at `0x007ADA50`. Police uses a
separate package whose internal name is `Police_Car_Select.fng`, while the
racer branch continues to use stock `Car_Select.fng`.

Disassembly established the complete ownership path:

1. `0x00585400` parses the FNG `PkHd`, hashes the package name and retains a
   pointer to a `{package name, screen factory}` record at metadata offset
   `+0x28`.
2. When the package is attached, `0x00585520` hashes its name again and calls
   the fixed-table dispatcher at `0x00571D60`. The dispatcher constructs the
   three-field factory argument `{record name, frontend owner, context}`.
3. The `Car_Select.fng` record points to factory `0x00570C00`, which allocates
   and constructs `CCarSelect` at `0x007C2BA0`.
4. The constructor stores the package name at `CCarSelect+0x10`, resolves the
   FNG objects, builds the native car list and initializes the garage camera.
5. `0x007ADA50` owns selected-car presentation; `0x007C1770` owns input and
   carousel notifications.

`CFEngScreenFactoryRegistry` extends both native boundaries. It creates a
stable record for `Police_Car_Select.fng`, and the parser associates the
custom FNG with that record while processing its `PkHd`. At `0x00585520`, the
stock dispatcher is allowed to run first. Since its fixed 178-entry table has
no custom name, the registry then builds the identical three-field argument
and delegates to the factory from the native `Car_Select.fng` record. This
preserves the native construction order and ownership contract.

The custom package name is deliberately placed in the factory argument, so
`CCarSelect+0x10` remains `Police_Car_Select.fng` for the whole controller
lifetime. The implementation neither renames nor borrows a stock record, and
ordinary Career remains unchanged.

The Motor Pool calls the native routine first and applies a branch-local
presentation pass:

Before opening the package, the Police route normalizes
`cFrontendDatabase+0x12C` to `0x101`. `CCarSelect` tests the low option bit in
its constructor/update path at `0x007C2780` and `0x007ADA50`; this selects the
isolated FEPlayerCar list prepared by the police-fleet pass and controller
flags `0xF0002`. The mode write is performed before screen construction, not
repaired after the list exists.

The independent bit `0x100` is consumed by the native camera-context selector
at `0x007A1E70`. It makes `GarageMainScreen` resolve
`angle_entry_career_manager` and `angle_final_career_manager`; the resulting
records are passed to `SelectCarCameraMover::SetTarget` at `0x007A95D6` and
`0x007BA0C7`. Consequently Police uses the same framing and interpolation as
the stock Career showroom without a timer, manual transform or custom
animation path. Leaving that bit clear resolves the `main_fe` pair and shows
the service car from the wrong side.

Bit 15 is deliberately clear. Runtime comparison established that `0x8001`
selects event `0x5415E304`, flags `0xF0001`, and the loaded Career/dealership
car source. That path exposes dealership cars instead of the service fleet
and does not correct the police preset's showroom orientation. Camera/model
presentation must therefore be fixed independently from the list mode.

| FNG object | Hash | Police presentation |
| --- | --- | --- |
| Heat group | `0xF2492598` | Hidden |
| Impound/tow-truck group | `0x75721326` | Hidden |
| Sell Car controls | `0xD42F677B` | Hidden |
| Debug vehicle-name group | `0xE0CB0567` | Hidden |
| Civilian manufacturer group | `0xB270BCB0` | Hidden |
| Current/total vehicle | `0x6F25A248` / `0xB2037BDC` | Native list position/count |
| Primary label/value | `0x19398802` / `0x1930B057` | Arrests |
| Secondary label/value | `0x20D113DC` / `0x20C83C31` | Service points |

The performance bars are separate objects and remain native. The generated
FNG authors alpha zero on every object in the removed branches, while
retaining their root objects for native-controller compatibility. The runtime
post-pass is retained because the stock routine may show the impound group
again for a newly selected car. Police challenge presets reuse development
frontend metadata; suppressing the complete debug-name and manufacturer
branches prevents `Debug: 911 Turbo` and an unrelated Mitsubishi plaque from
being presented as service-vehicle data. The position and total are counted
from `CCarSelect+0x2C` and its selected node at `+0x34`, rather than copied
from the FNG's authored `20/20` placeholders.
The Funds/Cost label nodes carry language hashes, so Police literals first use
`FEngSetLanguageHash` (`0x00525220`) with zero and then assign their text.
the concrete `Car_Select.fng` controller `Notify` at `0x007C1770` handles
keyboard `1` as `PAD_BUTTON0`
(`0xC519BFC3`); the Police detour consumes that message before the native Sell
Car dialog can open.

## FNG object descriptors and scene coordinates

The native descriptor builder at `speed.exe` `0x005BF940..0x005BFEF8`
associates object IDs with the following names instead of leaving the editor
to infer classes from property shapes:

| Type | Native name |
| ---: | --- |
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

The object factory at `0x005BEE70` and property dispatcher at `0x005C4670`
confirm that `Ot=2` owns the `Sb/St/Sj/Sl/Sw/SH` String properties, while
`Ot=1` consumes `If` as the resource-table index. The common `SA` handler at
`0x005C484A` copies the full per-type attribute array. In the centered native
640x480 scene, `SA[7]` is screen X, `SA[9]` is screen Y and `SA[8]` is depth;
Group position and scale are inherited by descendants. For Image variants,
`SA[14..15]` are bounds and `SA[19..20]` are scale. For String and Group,
`SA[14..15]` carry scale. Resource labels come from the `RsNm` chunk.

Static frontend Image nodes use the same 32-bit value for `Oh`/`OP[1]` as the
FrontB TPK texture BINKEY. Verified examples in `Car_Select.fng` include
`EA75CF9E CARSELECTLOCK`, `FBCBFA08 GREYCIRCLE`, `A5D0A7D2
HEAT_ICON_ADDITIVE` and `C30EA0A9 HEAT_ICON`. This makes an offline Preview
possible without guessing filenames: index FrontB DDS files by BINKEY and
look up the object hash. Objects with `If=0` identify the
`(Multi-Textured Image)` class and may be rebound or generated by runtime
scripts; absence of a matching BINKEY is therefore not a corrupt resource.
Their faithful offline fallback is the filled `SA` colour/alpha rectangle,
not a placeholder texture.

## Native one-button notification

### Public API: modal warning with OK

Use the existing adapter; do not duplicate the native call:

```cpp
#include "nfs/frontend_dialog.hpp"

using cpa::nfs::CFrontendDialog;

bool queued = CFrontendDialog::ShowOk(
    "MainMenu.fng",
    "Complete the main Career prologue first.");
```

Contract:

- `ShowOk(const char* ownerPackage, const char* text)` runs on the frontend/main
  thread while the owning package is active. Both arguments must be nonempty.
- `text` is literal text in the active game's encoding, not UTF-8 or a language
  hash. The adapter passes it through `"%s"`, so percent signs are literal.
  Localize/encode the message before calling; OK uses the native language key.
- `true` means a native dialog request was queued; it does not independently
  verify visibility. `false` means invalid arguments, unsupported native factory,
  or a zero request ID. `IsSupported()` checks the native factory signature,
  not package readiness.
- The native screen owns the single OK button, modal input and closing animation.
  Leave screen selection to the adapter's empty package override.
- The owner receives `CFrontendDialog::DismissedMessage` (`0x5295F506`). Handle
  it by clearing the caller's open/pending flag. Do not route it to a stock
  business action or manually switch screens to close the warning.
- Prevent duplicate requests while the warning is open. In a MainMenu activation
  callback, return `true` for a blocked action, including a failed dialog request:
  `CMainMenuFramework` consumes that input and skips native transition processing.
  Return `false` for a successfully prepared native transition, including its
  repeated notifications. Otherwise native BUTTON_PRESSED can hide and disable
  the menu even though entry was rejected.

Existing callers: `CPoliceCareerMenu::OnActivate` (prologue restriction) and
`plugin.cpp` (fleet unlock notification). Police clears its pending flag in
`OnNotify` on `DismissedMessage`.

Gameplay confirmation: on 2026-09-09 the developer confirmed that the warning
and restoration of the hidden UI after OK work after fixing input consumption.
This confirmation does not establish a separate test of every input device,
profile state or the fleet notification caller.

### Native implementation evidence


The direct-text one-button wrapper is `0x00598970`, delegating to
`0x005988B0`. The latter writes `1` to descriptor `+0x22C` at
`0x00598931`. The seven fixed arguments are:

```cpp
uint32_t __cdecl CreateDirectGenericDialog(
    const char* ownerPackage,
    const char* dialogPackage,      // "": native context-selected screen
    uint32_t dialogType,            // 1
    uint32_t buttonText,            // 0x417B2601: OK
    uint32_t buttonResponse,
    uint32_t dismissResponse,
    const char* format,
    ...);
```

The stock call at `0x00512C12` supplies these seven arguments, including an
empty package override. `0x0059842B` then selects `Dialog.fng` in frontend
or `InGameDialog.fng` when game-flow state is 6. Passing
`GenericDialog_MED.fng` explicitly was incorrect: the API still allocated a
request ID but no visible warning appeared. A nonzero return value means
queued, not visibly constructed. The adapter
uses `0x5295F506` (`CPA_DIALOG_DISMISSED`) for both response fields, so
acknowledging a Police notification does not trigger a stock MainMenu route.
Police entry clears its duplicate-dialog guard on that message.

The earlier interpretation of `0x00598BB0` / `0x00598C00` as one-button
factories was incorrect. They enter `0x00598AE0`, which writes **2** to the
button count at `0x00598B8B`. `0x70E01038` and `0x417B25E4` are the localized
**Yes** and **No** labels, not skin/layout identifiers. `0x34DC1BCF` is not
the OK caption. These mistakes produced a Yes/No prompt and passed a stock
response to MainMenu, entering the online-account flow.

Validation: compare the wrapper signature with the installed speed.exe,
resolve the OK label in English.bin/Russian.bin, and build Release.
In-game checks: click Police before completing the prologue, confirm there
is only OK, dismiss using mouse/Enter/Back, and repeat. The main menu must
remain active; no online menu or Police branch should open. Then load a
profile past the prologue and verify Police entry still works.

## Recommended Police Career entry

The reusable implementation of this path is documented in
[`MAIN_MENU_FRAMEWORK.md`](MAIN_MENU_FRAMEWORK.md); Police Career now registers
as a client instead of owning these hooks.

Use the stock `UIMain` construction pipeline rather than extending the
already-finalized carousel:

1. Before `FEPackage::Startup`, clone the next contiguous `option_N` object so
   Startup connects its resources and includes it in the renderer graph.
2. Chain the direct `BuildOptions` call at `0x0054FD11` to retain the active
   `UIMain` pointer without replacing the method body.
3. Chain the final `GetFEngPackageLastButton` call at `0x005451F3`. Immediately
   before forwarding that call, allocate and construct the Police Career
   `IconOption`, give only it the custom two-entry vtable, and add it through
   `0x00573960`.
4. Let the untouched controller `+0x40` finalization pass consume the complete
   list. Do not move links, borrow a padding image, set positions, set object
   size/alpha, or run a parallel animation timer.
5. Keep post-refresh work limited to the dedicated texture and selected label;
   neither operation changes controller-owned geometry or transition state.
6. On `BUTTON_PRESSED`, write the Police Career sidecar/profile intent and use
   the stock Career route. Do not set `FrontendDatabase+0x12C`.

Because Extra Options is loaded in the current installation, both relative
call hooks resolve and retain the active target before replacing the operand.
The factory wrapper is chained as well. This preserves earlier menu extensions
instead of assuming the call still points directly at stock code.

## Boundaries still requiring a dynamic validation pass

This analysis deliberately did not attach a debugger to or mutate the running
game. Before enabling the new entry by default, validate in a disposable test
session:

- the live factory after Unlimiter/Extra Options initialization;
- ownership/destruction order for a custom `IconOption` vtable in every exit
  path;
- exact mouse-region binding for a ninth/extra main-menu option;
- controller wrap-around and remembered-button behaviour;
- transition arguments for the chosen Police Career landing screen;
- save/profile cancellation and memory-card error paths.

Those checks are integration validation, not missing static addresses. The
object, message, option, screen-stack and factory surfaces needed to implement
the menu entry are now mapped.
