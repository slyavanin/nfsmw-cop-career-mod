# Police Career mode

## Product decision

Police Career is a separate career profile, not a police-car unlock layered on
top of the street-racer campaign. Ordinary Career remains byte-for-byte native
unless the player explicitly starts or converts a Police Career profile.

The game may continue using `UserProfile::CurrentBin` as a hidden compatibility
index for event availability, world regions, rewards and save stability. The
player-facing meaning of that index is replaced completely: it selects a
police rank, an active case and the next warrant operation rather than a
Blacklist rival.

## Player loop

1. Select **POLICE CAREER** from the main menu and create a dedicated profile.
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

Police Career uses one dedicated native NFSMW profile. The game remains the
only owner of the profile serializer: `CurrentBin`, completed events,
`FEPlayerCarDB`, the selected car, installed performance parts and visual
customization all stay in the ordinary `NAME\\NAME` save and pass through the
stock dirty/save path.

CopPlayerAlly places a small versioned
`NAME.CopPlayerAllyPolice` sidecar beside that native file. It contains only:

- the Police Career identity marker;
- a stable native profile-name/file-size fingerprint;
- police-only counters that have no proven checksum-covered slot in the stock
  format;
- a cached service-car key used for recovery, never the car record itself.

The sidecar is written through `.new` plus `MoveFileEx(REPLACE_EXISTING |
WRITE_THROUGH)`. Its checksum and version are validated before the profile is
accepted. Mutable native header/checksum bytes are deliberately excluded from
the fingerprint, otherwise every normal game save would invalidate the
identity marker.

The persistence bridge chains the supported executable's `CreateFileA` and
`CloseHandle` IAT slots (`0x008902AC` and `0x00890078`). File observation is
restricted to the native `...\\NFS Most Wanted\\NAME\\NAME` shape. Merely
enumerating a save never marks it as Police Career: after Profile Manager
returns, the bridge matches the active `UserProfile` name (the native getter at
`0x0056DB00` is `return this`) to an observed path.

A future in-save marker is acceptable only after an unused, checksum-covered
field has been proven stable across new, midgame and completed saves. Police
Career never infers mode merely because a save happens to contain a `COP*`
vehicle.

## Story and media

Street-racer Blacklist movies and reward-card scenes are suppressed only for a
Police Career profile. The first release replaces them with text briefings and
stock police radio. Custom video or voiced briefing assets are optional polish,
not a dependency for the campaign loop.

## Delivery order

1. Police Career profile identity and main-menu entry.
2. Starter cruiser and Motor Pool restrictions.
3. Briefing/Active Case frontend adaptation.
4. Service Points, operation ratings and promotion thresholds.
5. Warrant-operation chapter completion and promotion flow.
6. Cutscene suppression, conversion tooling and full campaign regression.

The first playable milestone is complete when a new Police Career profile can
start with `COPMIDSIZE`, open a re-themed first case, arrest every racer in its
first operation, save, reload and resume without touching an ordinary Career
profile.

## Police menu shell

Selecting **Полиция** now enters a declarative variant of the stock
`MainMenu_Sub.fng` Career screen. The game still owns the FNG, carousel,
animation and the native Continue/New/Load actions. The variant is active only
while Police Career intent is set and changes:

- the two stock title nodes to `меню полиции`;
- the captions to `Продолжить`, `Новая служба` and `Загрузить`;
- `CAREER_DATA` to closed cases out of 15;
- `BOUNTY_DATA` to the Police Career rank tier out of 5;
- `CASH_DATA` to unlocked department vehicles out of 4.

The values are derived from the active profile's native `CurrentBin`, through
`PoliceCareerProgression` and `PoliceFleetProgression`. Pressing Back clears
Police Career intent before returning to the ordinary main menu.

The action contract is intentionally different from the three stock Career
handlers recovered from `speed.exe`:

| Police action | Behaviour |
| --- | --- |
| **Продолжить** | Delegates to stock Resume (`0x0051FF10`) only when the active native profile has a valid Police sidecar. Otherwise it requests a Police profile. |
| **Новая служба** | Opens stock `MC_ProfileManager.fng`; it never invokes racer `CStartNewCareer` (`0x00532150`) on the current save. Only a profile that did not exist when the action began receives a new Police sidecar. |
| **Загрузить** | Opens stock `MC_ProfileManager.fng` and accepts only a profile with a valid Police sidecar. It no longer delegates to the stock Career action at `0x00532080`, whose real destination is `Car_Select.fng`. |

Selecting an existing racer profile from **Новая служба** is rejected rather
than silently converting it. Selecting an ordinary racer profile from
**Загрузить** leaves Police Career inactive. Back/cancel never creates a
sidecar. This closes the two stock-menu gaps without replacing the game's
profile UI, serializer or car database.

Before **Новая служба** opens Profile Manager, all existing native profiles
are snapshotted and the active profile name is retained as a second guard. If
that snapshot cannot be proven complete, the action is blocked. A sidecar is
created only when the selected active profile has a different name and did not
exist in the snapshot; file enumeration alone can never convert a racer save.
