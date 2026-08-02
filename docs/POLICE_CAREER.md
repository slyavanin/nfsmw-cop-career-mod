# Police Career mode

## Product decision

Police Career is a separate branch inside the currently loaded player profile,
not another entry in the game's Profile Manager. Ordinary Career keeps its
native progression and selected racer car; Police intent selects the service
branch, its progress sidecar and the isolated Motor Pool view.

The racer's `UserProfile::CurrentBin` stays native. Police progression uses a
separate service bin in the sidecar; adapters pass that value explicitly to
rank, case and fleet logic instead of reading the Blacklist index by accident.

## Player loop

1. Select **POLICE CAREER** from the main menu and start a service branch.
2. Receive the patrol cruiser from the department motor pool.
3. Complete patrol and pursuit operations by arresting every required racer.
4. Earn Service Points and complete rank requirements.
5. Launch the chapter's warrant operation and arrest its priority suspect.
6. Close the case, receive a promotion and unlock the next fleet tier.

Crossing the finish line never completes a police operation. An operation is
won only when all mandatory suspects are arrested; it is lost when a mandatory
suspect escapes, finishes or becomes impossible to arrest.

## Progression presentation

| Native bin | Player-facing assignment | Fleet tier |
| --- | --- | --- |
| 16-13 | Patrol Officer | `COPMIDSIZE` patrol cruiser |
| 12-9 | Senior Patrol Officer | `COPGTO` state interceptor |
| 8-5 | Pursuit Specialist | `COPSPORT` undercover interceptor |
| 4-2 | Federal Task Force | `COPSPORTHENCH` federal response unit |
| 1 / finale | Sergeant, Major Crimes | Complete motor pool |

Each native Blacklist chapter becomes an **Active Case**. Rival biography,
strength and challenge panels become suspect identity, known vehicle, threat
assessment and warrant requirements. Bounty is presented as Service Points;
milestones become commendation requirements; rival races become warrant
operations.

Service Points come from arrests, higher threat levels, quick containment and
completed support objectives. Escaped suspects, civilian collisions and
excessive property damage reduce the operation rating. These modifiers affect
promotion progress, not the native pursuit state machine.

## Safehouse information architecture

- **Briefing** replaces the reputation overview.
- **Active Case** replaces the Blacklist dossier and rival biography.
- **Operations** replaces the race sheet.
- **Commendations** replaces milestones and bounty requirements.
- **Motor Pool** replaces the consumer garage and car lot.
- **Service Record** replaces Rap Sheet presentation.

The first implementation should adapt the existing Safe House packages and
screen topology. This preserves native navigation, controller focus and save
flow. A dedicated package is justified only where the stock topology cannot
represent the required information.

## Motor pool rules

Service vehicles are created through the native `FEPlayerCarDB` preset and
career-record constructors so car selection, physics and saving remain native.
The Police Career frontend presents them as borrowed department assets:

- no purchase price;
- no sale action;
- no impound strikes;
- no civilian visual or performance customization;
- no appearance in the ordinary car lot;
- automatic issue after promotion;
- previous tiers remain available as sidegrades.

The existing `CFrontendCareer` capacity checks and idempotent preset detection
are retained as the low-level assignment mechanism. It may run only after the
active profile has been positively identified as Police Career.

## Profile identity and persistence

Police Career is attached to the active native `NAME\\NAME` profile. The game
remains the only owner of `FEPlayerCarDB`, installed parts and the stock dirty/
save path. Police-specific progression is authoritative in the sidecar so the
racer's native `CurrentBin` is never mistaken for a service rank.

CopPlayerAlly places a small versioned
`NAME.CopPlayerAllyPolice` sidecar beside that native file. It contains only:

- the Police branch identity marker;
- a stable native profile-name/file-size fingerprint;
- police-only counters that have no proven checksum-covered slot in the stock
  format;
- a cached service-car key used for recovery, never the car record itself.
- a cached racer-car key which shadows the shared native `CurrentCar` only
  while the Police branch owns that field.

`UserProfile::CurrentCar` is not branch-aware. Before a Police garage is
built, the current civilian key is captured and the cached service key is
selected; before an ordinary Career garage is built, the service key is
captured and the exact cached civilian key is restored. Both keys are validated
against their actual `FEPlayerCarDB` records before use, so an obsolete or
cross-branch key is never selected. Version-1 sidecars migrate in place to the
two-key version-2 layout after the next successful branch synchronization.

The native selector does not use `UserProfile::CurrentCar` alone. The stock
path at `speed.exe` `0x0057F617-0x0057F636` writes the same key to the active
player state at `FrontendDatabase + 0x1C + activePlayer * 0x18 + 0x10`.
Branch switching mirrors both writes before the stock screen transition starts;
otherwise garage construction can retain the previous branch's rendered and
spawned vehicle even though `UserProfile::CurrentCar` and the diagnostic log
already show the new key. The package-startup path repeats the idempotent
selection as a guard, after validating the key against the branch's visible
career records.

The sidecar is written through `.new` plus `MoveFileEx(REPLACE_EXISTING |
WRITE_THROUGH)`. Its checksum and version are validated before the profile is
accepted. Mutable native header/checksum bytes are deliberately excluded from
the fingerprint, otherwise every normal game save would invalidate the
identity marker.

The persistence bridge chains the supported executable's `CreateFileA` and
`CloseHandle` IAT slots (`0x008902AC` and `0x00890078`). File observation is
restricted to the native `...\\NFS Most Wanted\\NAME\\NAME` shape. Merely
enumerating a save never activates Police mode: the bridge matches the active
`UserProfile` name (the native getter at `0x0056DB00` is `return this`) to the
observed path, while explicit menu route intent selects the Police branch.

A future in-save marker is acceptable only after an unused, checksum-covered
field has been proven stable across new, midgame and completed saves. Police
Career never infers mode merely because a save happens to contain a `COP*`
vehicle.

## Story and media

Street-racer Blacklist movies and reward-card scenes are suppressed only while
the Police branch is active. The first release replaces them with text briefings and
stock police radio. Custom video or voiced briefing assets are optional polish,
not a dependency for the campaign loop.

## Delivery order

1. Police branch identity and main-menu entry.
2. Starter cruiser and Motor Pool restrictions.
3. Briefing/Active Case frontend adaptation.
4. Service Points, operation ratings and promotion thresholds.
5. Warrant-operation chapter completion and promotion flow.
6. Cutscene suppression, conversion tooling and full campaign regression.

The first playable milestone is complete when a new service branch can start
with `COPMIDSIZE`, open a re-themed first case, arrest every racer in its first
operation, save, reload and resume without changing the racer branch.

## Police menu shell

Selecting **Полиция** now enters a declarative variant of the stock
`MainMenu_Sub.fng` Career screen. The game still owns the FNG, carousel,
animation and the native option objects. The variant is active only
while Police Career intent is set and changes:

- the two stock title nodes to `меню полиции`;
- the captions to `Продолжить`, `Автопарк` and conditional `Сохранить`;
- `CAREER_DATA` to closed cases out of 15;
- `BOUNTY_DATA` to the Police Career rank tier out of 5;
- `CASH_DATA` to unlocked department vehicles out of 4.

The values are derived from the Police sidecar's service bin, through
`PoliceCareerProgression` and `PoliceFleetProgression`. Pressing Back clears
Police Career intent before returning to the ordinary main menu.

The action contract is intentionally different from the three stock Career
handlers recovered from `speed.exe`:

| Police action | Behaviour |
| --- | --- |
| **Продолжить** | Ensures the active profile has a Police sidecar, then delegates to stock Resume (`0x0051FF10`). |
| **Автопарк** | Ensures the Police branch exists and delegates to the stock third handler (`0x00532080`), whose real destination is `Car_Select.fng`. |
| **Сохранить** | Retains the conditional stock save action; the native save and Police sidecar are flushed together. |

The stock **Новая карьера** option is suppressed at its constructor callsite
before the native carousel finalization pass. Therefore it is absent only from
the Police variant, while spacing, navigation and animation are recalculated by
`speed.exe`; the ordinary Career screen keeps the option unchanged.

Back clears Police route intent and returns to the ordinary main menu. No
Police submenu action opens Profile Manager, so profile creation/loading can no
longer leak into this flow. The Motor Pool receives the Police sidecar's rank
and cached service car instead of the racer's native Blacklist bin.

`MainMenu.fng` startup is also treated as the authoritative completion of a
return from the Police submenu. This covers the native early-construction pass
where `MainMenu_Sub.fng` exists before its option ring is linked and therefore
cannot yet receive the framework's `PAD_BACK` notification. The pending route,
Police intent and branch car are finalized there, allowing the sequence
Police -> Back -> Police to rebuild the submenu normally instead of consuming
the second activation as a duplicate transition.

The stock Career handler is still used to enter the submenu, so its Back path
normally restores the Career icon as `MainMenu.fng`'s last button. At Police
activation the framework records the custom option's real one-based controller
index through `speed.exe` `0x0050E780`. On the next MainMenu package startup it
publishes that index through the stock `SetFEngPackageLastButton` function
(`0x00571EB0`) before UIMain builds its carousel. Consequently Back returns
with **Police** focused, including the native distance styles and transition,
without writing `IconScrollerCurrentOption` directly.
