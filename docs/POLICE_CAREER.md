# Police Career mode

## Product decision

Police Career is a separate branch inside the currently loaded player profile,
not another entry in the game's Profile Manager. Ordinary Career keeps its
native progression and selected racer car; Police intent selects the service
branch, its progress sidecar and the isolated Motor Pool view.

The racer's `UserProfile::CurrentBin` stays native. The Police sidecar stores
XP for service ranks and a separate story-case index. Fleet adapters receive
the XP-derived rank bin explicitly, never the story or native Blacklist index.

## Experience and promotions

Police ranks depend only on cumulative XP, independently of story cases.

| Total XP | Rank | Newly eligible fleet vehicle |
| --- | --- | --- |
| 0 | Patrol Officer | Starter Ford patrol cruiser |
| 25,000 | Senior Patrol Officer | Pontiac GTO police interceptor |
| 100,000 | Pursuit Specialist | Chevrolet Corvette undercover interceptor |
| 250,000 | Federal Task Force | Chevrolet Corvette federal response unit |
| 500,000 | Sergeant, Major Crimes | No additional vehicle |

Each confirmed player arrest awards `floor(Heat) * 1,000 XP`, in both free roam
and races. Fractional progress towards another Heat level does not award that
level early. The last live target Heat is retained across roster refreshes and
native busted cleanup; if neither it nor native Heat is available, a confirmed
arrest uses the minimum pursuit level 1. Free-roam first-arrest latches and the
race's deduplicated arrested-opponent collection are the award boundaries.
Arrests and per-car counts are saved together immediately, and a later race
loss does not revoke arrest XP. Other AI officers' independently resolved
arrests do not call this player-arrest award path.

A successful Career race additionally awards XP equal to its native cash prize.
The adapter calls the same RaceParameters getter as the native Career winner
payout; Quick Race and Challenge contexts receive no race-completion XP.
Each newly completed race can award XP, including replays and races after the
last case. The finalized race state prevents results-screen refreshes from
awarding it again. A failed race gives no completion XP. Old fixed operation
and warrant rewards are removed; rating, damage and elapsed time do not modify XP.

Crossing an XP threshold queues a persistent phone promotion message and unlocks
vehicle eligibility. A reward crossing several thresholds queues each new rank.
Promotion does not issue or select a car: newly eligible vehicles remain free
purchases at the dealer. XP is not spent on promotion and continues accumulating
at the maximum rank, with saturation at the uint32 limit.

### Progress display

The Police submenu's three native statistic rows show:

- **Experience / Опыт**: total XP, for example `27000 XP`.
- **Rank / Ранг**: current tier, for example `2/5`.
- **To rank (XP) / До звания (XP)**: XP still needed, for example `73000`;
  `MAX` at the final rank.

These replace the previous closed-case and unlocked-vehicle counters. The
pursuit board's existing Bounty value previews the XP for arresting the focused
suspect with an explicit `XP` suffix, in free roam as well as races. It never awards XP itself. The promotion
phone message names the earned rank and any newly eligible vehicles.
The target name in both the active pursuit panel and the start-pursuit request
now includes its reward, for example `Volkswagen Golf GTI  +3000 XP`. The text
buffer is expanded and the existing FNG width fitting keeps the name and XP in
one line. Preview and award use the same Heat resolver, retaining the last live
level during native arrest cleanup; the preview also respects XP saturation.

A first confirmed player arrest queues a native generic HUD score notification
with the full vehicle name and `+<awarded> XP`. Its priority and color match the
stock takedown call at `0x00595C8C`; it does not change police takedown counters.
The amount comes back from the profile's actual XP increment, not a second
award calculation. Multiple notices are serialized with three seconds for each
accepted notice. Race results wait for this queue; rejected requests retry for
up to five seconds each, then log and release the results transition. Exiting
Police gameplay clears pending notices. HUD and name pointers are not retained.

Text uses the existing Russian/English localization path; no resource rebuild
is required. Layout and phone delivery still need in-game verification.

### Story campaign

`PoliceCampaignDirector` retains 15 independent cases from Sonny through Razor.
The first four require three regular operations, the next four require four,
and the remaining seven require five. Preparation unlocks a warrant; only the
arrest of that case's Blacklist suspect closes it. An ordinary victory after
preparation, a different suspect, or a replay of a closed case cannot execute
the warrant. Successful stock police race objectives fill preparation in order,
until individual native event hashes are bound to operation IDs. Story progress
cannot unlock cars or grant a rank. `nCurrentBin` now represents only the story
case; every fleet adapter uses the XP-derived `SState::ServiceBin()` instead.

A police race is won by arresting all required opponents. Crossing the finish
line as the police player does not complete it; an escaped or otherwise lost
mandatory opponent prevents victory. Failed operations retain the current case.

### Blacklist races as a police player

Launch an available boss race from its normal event marker. There is no separate
Warrant operation menu entry, police-case matching gate, or preparation gate.
The pursuit starts after the countdown; arresting the boss wins that race,
including arrests made by AI police. Crossing the finish as the police player
is not a victory. The native rival series still owns its subsequent races.

Victory publishes first place and a finished PlayerCar before the native
NotifyRaceFinished handoff, which records the event win. The arrested opponent
remains busted/DNF and never enters the native finish notifier. This replaces
the separate successful-operation abandonment path, which did not credit the
native Blacklist race. Police sidecar statistics remain separate.
Before PhotoFinish, the event's native career-win bit (record+4, mask 2) is
verified. If missing, native RecordRaceResult (602320) records the outcome after
restoring the finished player at rank one; the finish notifier and rewards are
not replayed on retries. Boss victories send the player's winning placement
through `Game.NotifyRacePlacement(activity, player, 1)` after recording the
result. The activity is resolved from the current race parameters. This is
separate from NotifyRaceFinished, which writes standings/rewards but does not
send MNotifyRacePlacement. The native scenario owns post-race presentation and
the next rival event. The mod does not directly open PhotoFinish or abandon a
successful race.

Live debugger evidence, 2026-09-13, speed.exe PID 418473:
- After arrest, GRaceStatus still had play mode 1, active flag 1 and timer
  running 1, despite player rank 1/Finished and opponent rank 2/Busted.
- The script subscription map rooted at global 91E0D0 had zero subscribers for
  MNotifyFinished (type 0EF58DC9). Thus the previous activity-finished message
  could not advance this state. MEnterPostRaceFlow was also absent.
- MNotifyRacePlacement (122C89F1) had two live subscribers, including the
  current boss activity resolved from key DCB04C3E. The player simable's
  handle was 1. The replacement reports that activity, racer and placement.

Static evidence for speed.exe SHA256
`325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968`:
- SetRaceActivity (604ED0 -> 6031F0 -> 600A20) matches the activity key at
  compact record+0. The career win key at record+14, returned by 5FAB40,
  is a different identifier. Gameplay handle resolver 5E29E0 uses 5DD930.
- Game.NotifyRacePlacement is registered at 61E992..61E99C. Its cdecl sender
  at 60AA00..60AA41 takes (activity, ISimable, placement), constructs a
  28-byte message via 6044C0 and queues it with 654AF0. Payload offsets:
  +10 activity handle, +14 racer handle, +18 placement (hex offsets).
- A missing compact record/live activity defers handoff without repeating
  NotifyRaceFinished or rewards. Loading resets the prior event's state.

The replacement builds with mingw-release. On 2026-09-13 the developer
confirmed in-game that completion after arrest and starting the second boss
race both work normally. Saving/reloading was not separately confirmed.
The debugger subscription snapshot above explains the failed notifications;
the developer's gameplay check confirms the working transition.

A suspect finish or disabled patrol vehicle retains the police failure notice
and return to patrol. Neither case preparation nor a different police case
ends a race after its introductory scene.

Static evidence for executable SHA256
`325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968`:
NotifyRaceFinished calls UpdateRanks at 611A65 and checks first place at 611B11
before crediting the event. Comparator 5E31D0 ranks a finished participant ahead
of an unfinished opponent. These are source/ABI observations; arrest, results,
next rival race and profile reload still require an installed-build check.

### Native cash prize evidence

For the inspected `speed.exe` SHA256
`325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968`,
the winner path checks `GRaceStatus+0x1964 == 2` at `0x00611B84`, calls
`RaceParameters` method `0x005FB920` at `0x00611BA5`, converts its x87 float
result to an integer with `_ftol` at `0x00611BAA`, and credits
`UserProfile+0xB4` at `0x00611BB9`. The getter either decodes the compact event
record at `+0x22` or reads attribute `0xD8BAA07B`, returning via ST(0).
`GRaceStatusView::GetCareerCashReward` checks the context and getter signature,
then uses the same positive-value truncation. This is static executable
analysis; it does not establish that the current police finish bridge actually
runs the native cash-credit instruction in gameplay.

## Safehouse information architecture

- **Briefing** replaces the reputation overview.
- **Active Case** replaces the Blacklist dossier and rival biography.
- **Operations** replaces the race sheet.
- **Commendations** replaces milestones and bounty requirements.
- **Motor Pool** shows owned service vehicles. The dealer is a separate
  acquisition screen with the complete Police catalog.
- **Service Record** replaces Rap Sheet presentation.

The first implementation should adapt the existing Safe House packages and
screen topology. This preserves native navigation, controller focus and save
flow. A dedicated package is justified only where the stock topology cannot
represent the required information.

## Motor pool rules

Service vehicles are created through the native `FEPlayerCarDB` preset and
career-record constructors so car selection, physics and saving remain native.
The acquisition contract below supersedes automatic fleet assignment. It is
implemented in the source adapters described below; runtime verification is
still pending.

- Issue the starter patrol cruiser automatically when the Police branch is
  initialized. Reopening the branch must not issue another copy.
- Show the complete Police catalog at the dealer from the start of the Police
  branch, including vehicles locked by rank.
- In Police mode the dealer offers only Police vehicles. A locked vehicle can
  be previewed but cannot be purchased.
- An unlocked Police vehicle costs exactly zero. The confirmation and final
  purchase operation must use the same eligibility and price rules.
- Promotion unlocks purchasing; it does not create a career car record or
  change the currently selected service vehicle.
- The garage contains owned vehicles, rather than every unlocked vehicle.
  Acquiring an already owned fleet type is idempotent and does not create a
  duplicate. Previously purchased tiers remain usable after further promotions.
- Send a persistent informational message to the protagonist's phone on
  promotion. Include the new rank and the names of vehicles unlocked by that
  promotion. If there are none, say so explicitly. A garage OK dialog is not
  a substitute for this message.
- Ordinary Career retains its own catalog and prices. Vehicle selection now
  uses the stock interface and actions in both branches; Police-specific
  selector restrictions are deferred except for blocking sale of the last
  owned Police vehicle, which must remain available for selection.

Keep catalog membership, rank eligibility and ownership separate. Rank comes
from cumulative XP in the Police sidecar; ownership comes from native `FEPlayerCarDB` records.
Never use the racer's Blacklist bin as a service rank. Retain native capacity
checks and constructors for both starter issue and a successful purchase.

The fleet now uses model IDs from `Config/PoliceCareer/Fleet.ini`, with ten
stable slots including undercover sedans, GTOs, Corvettes and both SUVs. `Rank`
refers to `[Rank1]` through `[Rank16]` in `Ranks.ini`; `[Ranks] Count` selects
1–16 active ranks (ten shipped). Rank names and XP thresholds come from that file.
Service bins are computed internally as `17 - rank`, and remain separate from
Blacklist progress. Existing first-four model identities retain their slot bits.

The dealer builds rows for every successfully resolved model independently. A
missing model leaves only that slot out; it must not discard valid catalog rows.
The installed log reproduced this with a matched old sidecar, an owned starter,
and unsupported mask `0x10`, followed by the former complete-catalog failure.
Native selection is clamped to the resulting row count, including remembered
indices from older profiles. An empty catalog never invokes native selection.
This correction does not reset career progress or rewrite the profile.

The model adapter follows the stock catalog path at `0x00590FE3..0x00591010`:
resolve the lowercase model's `pvehicle` collection (class `0x4A97EC8F`) and its
`ecar` reference (`0x85885722`), initialize a source FECarRecord with native
`0x005815B0`, then use `CreateNewCareerCar` for ownership. The source record has
its own stable key and consumes a car-record slot, but no customization record.
Collection lookup uses `0x00456050` (cdecl, class/key); pvehicle instance creation
uses `0x004E4EA0` (thiscall, key/context/flags, ret 12); attribute access uses
`0x00454810` (thiscall, key/index, ret 8), followed by `0x0045A430` destruction.
The 0x14-byte Attrib instance is never copied. Model dependencies are guarded by
entrypoint signatures. These ABI observations come from the installed executable;
issuing, buying, saving and loading all ten vehicles still require gameplay checks.

Sidecar v8 wraps v7 and appends 16-bit pending/shown fleet masks and a checksum.
Readers for v1–v7 remain available; v7 XP is preserved. v8 is not readable by an
older mod. Rank notification IDs still fit the existing fifteen promotion slots.

### Implementation, 2026-09-10

`CPoliceGarage` installs a coordinated set of signature-checked adapters. If
installation fails, installed jumps are restored and entry into Police Career
is blocked before profile or vehicle changes. Ordinary Career uses the original
functions. The inspected installed EXE has SHA256
`325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968`.

- `CFrontendCareer::IssueUnlockedPoliceFleet` restores owned vehicles and
  creates only the missing starter by default. Its explicit purchase index is
  used only after dealer confirmation and current-rank validation. Existing
  cars from older versions remain owned.
- `PreparePoliceDealerCatalog` creates stock model source records, not career records.
  The Police branch of `CCarSelect` list construction at `0x007BF7B0` uses
  four native 16-byte nodes with preset keys at `+8` and lock flags at `+12`.
  Allocation/free uses the same native heap as the stock list. Native selection
  at `0x007B4E20` retains ownership of model startup.
- Dealer price lookup at `0x00581730` returns zero for Police catalog entries.
  Custom confirmation at `0x00598BB0` has ten fixed arguments plus varargs and
  defaults to No. Confirmation rechecks the native profile, Police identity,
  screen, selected key, rank and capacity before native car construction.
  Stock purchase responses are consumed; the custom purchase never debits cash.
- Promotions create pending phone records with IDs 150 through 164, outside
  the stock range 0 through 149. The extended getter at `0x0056D720` returns
  sidecar-owned four-byte `SMSDatum` records. The mailbox loop at `0x00548B30`
  enumerates those extra IDs; outside Police they resolve to an empty record.
- Native receive at `0x005DDD20` sets unread state, assigns ordering and queues
  the stock phone event. Pending delivery waits for the career context and is
  retried at frontend/HUD boundaries. Read/deleted flags remain in the Police
  sidecar and are flushed after returning to the HUD or on native save.
- Native language lookup at `0x0056BB80` takes the hash in EDX. Its adapter
  supplies only the private SMS hashes and delegates every other hash. Mail
  has Russian/English sender, subject, rank and unlocked-vehicle text; Russian
  uses the active native character map rather than hardcoded font bytes.

No C++ build, test executable or gameplay scenario was run for this change.
The acceptance scenarios below remain the runtime verification checklist.

### Acceptance scenarios

1. A new Police branch receives one starter car; reopening and reloading do
   not add copies. All four catalog vehicles are visible at the dealer.
2. A locked vehicle remains previewable. Keyboard, mouse and confirmation
   paths cannot buy it or mutate money, selection or ownership.
3. At each unlock threshold, the correct vehicle becomes purchasable for
   zero. Buying it leaves money unchanged and adds the intended native car;
   cancelling leaves ownership and selection unchanged.
4. Promotion alone neither adds a car nor changes selection. Its phone
   message identifies the rank and newly opened vehicles and survives reload;
   reopening the garage does not duplicate delivery.
5. A full garage rejects the purchase without losing a source record or
   partially changing ownership. A delayed confirmation after a profile or
   branch change cannot complete the previous purchase.
6. Returning to ordinary Career restores its selected car, dealer catalog and
   prices. Police progress never changes the racer's Blacklist progress.

## Profile identity and persistence

Police Career is attached to the active native `NAME\\NAME` profile. The game
remains the only owner of `FEPlayerCarDB`, installed parts and the stock dirty/
save path. Police-specific progression is authoritative in the sidecar so the
racer's native `CurrentBin` is never mistaken for a service rank.

CopPlayerAlly places a small versioned
`NAME.CopPlayerAllyPolice` sidecar beside that native file. Version 7 contains:

- the Police branch identity marker;
- a stable native profile-name/file-size fingerprint;
- police-only counters that have no proven checksum-covered slot in the stock
  format;
- per-case operation masks, warrant completion and best operation ratings;
- cumulative XP, legacy service points for migration, total player arrests,
  escaped suspects and a monotonic progress generation;
- a cached service-car key used for recovery, never the car record itself.
- a cached racer-car key which shadows the shared native `CurrentCar` only
  while the Police branch owns that field.
- legacy fleet-notification masks for migration;
- fifteen persistent phone-message records, including unread/read/deleted state
  and delivery ordering;
- arrest counts keyed by the individual owned vehicle record.

`UserProfile::CurrentCar` is not branch-aware. Before a Police garage is
built, the current civilian key is captured and the cached service key is
selected; before an ordinary Career garage is built, the service key is
captured and the exact cached civilian key is restored. Both keys are validated
against their actual `FEPlayerCarDB` records before use, so an obsolete or
cross-branch key is never selected.

Version-1 through version-6 sidecars are accepted. XP is initialized to the
maximum of old service points and the XP threshold for the previously earned
rank, preserving earned ranks and vehicle eligibility. Version 7 reads XP
directly and never derives it from story progress. Closed cases are reconstructed
from the service bin, their operations and warrants are marked complete, and
any representable aggregate operation progress is migrated into the active
case. Fleet tiers already unlocked by an older sidecar are acknowledged during
migration, so an update does not replay historical notices. The next Police
result or native save writes the state back as version 7 (1824 bytes).

The old garage dialog has been removed. Pending notifications from version 4
are migrated to phone records; previously acknowledged historical notifications
are not replayed. New promotions queue one persistent record for each crossed XP rank threshold. A promotion without a newly unlocked car explicitly says so.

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
4. Arrest XP, native Career prize XP and independent rank thresholds.
5. Independent story completion and XP promotion flow.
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
- `CAREER_DATA` to total XP;
- `BOUNTY_DATA` to the XP-derived rank tier out of 5;
- `CASH_DATA` to remaining XP before the next rank, or `MAX`.

The values are derived from the Police sidecar's cumulative XP through
`PoliceCareerProgression`. Pressing Back clears
Police Career intent before returning to the ordinary main menu.

Both careers use the stock `Car_Select.fng` and its native controller.
The Police-specific presentation, custom factory alias, camera/manufacturer/
performance corrections and sale-input guards have been removed. Native
widgets and actions provide the baseline for subsequent work. A targeted
guard now rejects sale of the last owned Police vehicle before native deletion;
other sales retain the stock behavior. The old custom
FNG is no longer selected; no stock resource is overwritten.

The shared screen does not merge the garages: owned records are filtered by
career before package startup. Branch switching still captures the departing
car and restores the other branch's remembered car, using separate sidecar
keys. Starter issue, dealer purchases, rank locks and promotion mail remain
unchanged. This selector rollback still needs in-game verification of both
lists and selections across branch switches and profile reloads.

The action contract is intentionally different from the three stock Career
handlers recovered from `speed.exe`:

| Police action | Behaviour |
| --- | --- |
| **Продолжить** | Ensures the active profile has a Police sidecar, then delegates to stock Resume (`0x0051FF10`). |
| **Автопарк** | Ensures the Police branch exists and switches to stock `Car_Select.fng` through native `FEngSwitchScreen` (`0x00525940`). |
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

### Per-vehicle arrests in the Police selector

The stock `Car_Select.fng` remains in use. A Police-only presentation pass
hides heat and the entire impound group (truck and crosses), removes Fines Due,
and replaces the Bounty row with `Arrests:` / `Аресты:`. The short label fits
the stock text field; the count refers to the selected vehicle.
It resolves nodes after native refresh and successful package Startup, without
retaining node pointers. The dealer and Racer presentation are unaffected.

Each count belongs to a native owned-car key, not a fleet model or the currently
highlighted frontend car. The driving profile's current service-car key is
recorded on the first free-roam arrest latch or a successful, deduplicated
`AddArrestedOpponent`. Race results and HUD refresh do not increment it.
Successful sale clears the departing car's count before that key can be reused.
Older sidecars start per-car counts at zero; historical totals cannot be
attributed retrospectively. The version-7 sidecar preserves prior progression,
branch selections and phone data, with the existing checksum/atomic write path.

Build and runtime checks remain pending: first entry and carousel changes,
Showcase return, one arrest per car, repeated arrest ticks, restart/profile
reload, sale/reacquisition, and return to the Racer garage and Police dealer.

### Nearby patrol joining an active chase (2026-09-10)

Rider session `speed (202275)` identified a patrol AIVehicle at `0x092A824C`
(vtable `0x00892480`), IVehicle `0x0301F7AC`, with no pursuit (`AI+0x70`)
and an empty personal target (`0x03020430+0x1C`). Its squared distance to
racer IVehicle `0x0300645C` was 8216.21191 (about 90.6 m), inside the
installed SpeedDetection range of 140 m. The racer's pursuit `0x03018DB8`
was in state 0 with three native police vehicles; the player was also engaged.
Two AICopCar personal targets explicitly referenced racer `0x030063DC`,
which meets the rejected `assignedCops >= 2` threshold.

`RepairCopTargets` sent the unassigned patrol to `SelectBalancedTarget(...,
true)`, whose two-assignment cap rejected that racer before distance handling.
The source now distinguishes joining an existing InitialChase/BackupRequested
pursuit from starting enforcement: the existing chase bypasses the initial
violation/two-car gates. Target identity, current-world validity, terminal
state rejection and the proximity limit remain enforced. Assignment still
uses the existing native cop-goal path; no forced roster edits or spawns were
added. Cooldown does not gain this exception.

The source change is not built/installed. Live state was inspected, but patrol
joining with the new code still requires gameplay verification.
