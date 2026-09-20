#include "nfs/milestone_menu.hpp"

#include "core/calling_conventions.hpp"
#include "core/function_detour.hpp"
#include "nfs/feng_package.hpp"
#include "nfs/mw05/native.hpp"

#include <cstdio>
#include <cstring>
#include <algorithm>
#include <vector>

namespace cpa::nfs
{
namespace
{
// speed.exe SHA256 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
// UIMilestones: factory 571440 -> constructor 55A9A0, size EC.
// Primary Notify 551F80 takes ECX + four stack arguments (ret 10).
// Its secondary grid at +2C forwards through 55AC90. Build 552440,
// selection/map refresh 5481C0 and grid refresh 52FB70 take only ECX.
// Police launch resolves a native milestone location without passing custom
// grid options to the stock racer-specific Notify implementation.
constexpr std::uintptr_t kNotify = 0x00551F80u;
constexpr std::uintptr_t kBuild = 0x00552440u;
constexpr std::uintptr_t kMapRefresh = 0x005481C0u;
constexpr std::uintptr_t kGridRefresh = 0x0052FB70u;
constexpr std::size_t kGridOffset = 0x2Cu;
constexpr std::size_t kSelected = 0x44u;
constexpr std::size_t kPackage = 0x10u;
constexpr std::uint32_t kConfirm = 0xC3960EB9u;
constexpr std::uint32_t kLaunch = 0xD05FC3A3u;
// Arrest textures belong to different resource lifetimes: FrontB is not
// resident during driving, while InGameA supplies the HUD handcuffs.
constexpr std::uint32_t kInGameArrestIcon = 0x37597C4Eu; // BUSTED_ICON
constexpr std::uint32_t kSafehouseArrestIcon = 0x28D4FE33u; // MARKER_ICON_MISC_JAIL
constexpr std::uint32_t kQuickArrestIcon = 0x831B7EBEu; // MILESTONE_PURSUIT_MAXTIME
constexpr std::uint32_t kHeatIcon = 0xC30EA0A9u; // HEAT_ICON
constexpr std::uint8_t kNotifyBytes[] = {0x64, 0xA1, 0, 0, 0, 0};
constexpr std::uint8_t kBuildBytes[] = {0x53, 0x55, 0x56, 0x8B, 0xF1};
constexpr std::uint8_t kMapBytes[] = {0x83, 0xEC, 0x14, 0x57, 0x8B, 0xF9};
constexpr std::uint8_t kGridBytes[] = {0x83, 0xEC, 0x28, 0x53, 0x56};
FunctionDetour notifyHook, buildHook, mapHook, gridHook;
FunctionDetour overviewHook, bountyNotifyHook;
FunctionDetour milestoneHudHook;
constexpr std::uintptr_t kMilestoneHudTick = 0x0059F7C0u;
constexpr std::uint8_t kMilestoneHudBytes[] = {0x83, 0xEC, 0x28, 0x56, 0x8B, 0xF1};
MilestoneMenuCallbacks callbacks;
bool installed = false;
constexpr std::uintptr_t kOverview = 0x0052EE50u;
constexpr std::uint8_t kOverviewBytes[] = {0x83, 0xEC, 0x30, 0xA1, 0x3C, 0xCA, 0x91, 0x00};

template<class T> T Native(std::uintptr_t address)
{
    return reinterpret_cast<T>(GameMemory::Rebase(address));
}

void CPA_FASTCALL MilestoneHudTick(void* widget, void*, unsigned argument)
{
    // Native HudMilestones::Update has one stack argument (ret 4). Its
    // no-local-offender branch at 59FC0F starts the OUT animation every time
    // our police HUD has selected IN. Only one writer may own this subtree.
    if (installed && callbacks.active()) return;
    reinterpret_cast<void(CPA_THISCALL*)(void*, unsigned)>(milestoneHudHook.trampoline)(widget, argument);
}

bool Active(void* screen)
{
    if (!installed || !callbacks.active() || !GameMemory::IsReadable(screen, 0xECu)) return false;
    const auto name = game::Field<const char*>(screen, kPackage);
    return (GameMemory::IsReadable(name, sizeof("InGameMilestones.fng")) && !lstrcmpiA(name, "InGameMilestones.fng")) ||
        (GameMemory::IsReadable(name, sizeof("SafehouseMilestones.fng")) && !lstrcmpiA(name, "SafehouseMilestones.fng"));
}

bool PoliceScreen(void* screen, const char* inGame, const char* safehouse, std::size_t size)
{
    if (!installed || !callbacks.active() || !GameMemory::IsReadable(screen, size)) return false;
    const auto name = game::Field<const char*>(screen, kPackage);
    return (GameMemory::IsReadable(name, std::strlen(inGame) + 1u) && !lstrcmpiA(name, inGame)) ||
           (GameMemory::IsReadable(name, std::strlen(safehouse) + 1u) && !lstrcmpiA(name, safehouse));
}

void CPA_FASTCALL BountyNotify(void* screen, void*, std::uint32_t message, void* object,
                               std::uint32_t param1, std::uint32_t param2)
{
    if (PoliceScreen(screen, "InGameBounty.fng", "SafehouseBounty.fng", 0x170u) &&
        (message == 0x0C407210u || message == 0xC3960EB9u || message == 0xD05FC3A3u))
    {
        // Same selected event lookup as native RefreshMap 548386..548393.
        const auto option = game::Field<void*>(screen, 0x44u);
        auto** slot = Native<void**>(0x0091E00Cu);
        if (!GameMemory::IsReadable(option, 0x1Cu) || game::Field<std::uint8_t>(option, 0x16u) ||
            !GameMemory::IsReadable(slot, sizeof(*slot)) || !GameMemory::IsReadable(*slot, 0x2BCu)) return;
        const auto event = Native<std::uint32_t(CPA_THISCALL*)(void*, unsigned)>(0x005DDB00u)(
            *slot, game::Field<unsigned>(option, 0x18u));
        if (event) callbacks.bounty(game::Field<const char*>(screen, kPackage), event);
        return; // Launch may destroy this screen; no native offender path.
    }
    using NotifyFn = void(CPA_THISCALL*)(void*, std::uint32_t, void*, std::uint32_t, std::uint32_t);
    reinterpret_cast<NotifyFn>(bountyNotifyHook.trampoline)(screen, message, object, param1, param2);
}

unsigned OpponentBin()
{
    const auto* value = Native<const unsigned*>(0x0091CA3Cu);
    return GameMemory::IsReadable(value, sizeof(*value)) ? *value : 0u;
}

constexpr std::uint32_t Hash(const char* name)
{
    // FEng bStringHash (460BF0), not the attribute database hash.
    std::uint32_t hash = 0xFFFFFFFFu;
    while (*name) hash = hash * 33u + static_cast<unsigned char>(*name++);
    return hash;
}

bool RaceWinsComplete(unsigned bin)
{
    // Same record and getters used by 52EE50..52EF48 for Race Wins and its check.
    constexpr std::uint8_t lookup[] = {0x53, 0x55, 0x56, 0x8B, 0xF1};
    constexpr std::uint8_t wins[] = {0x0F, 0xB7, 0x41, 0x1A, 0xC3};
    constexpr std::uint8_t required[] = {0x6A, 0x00, 0x68, 0xDC, 0xFE, 0x17, 0xD6};
    auto** slot = Native<void**>(0x0091E004u);
    if (!GameMemory::MatchesCode(0x005E3980u, lookup) ||
        !GameMemory::MatchesCode(0x005DD1D0u, wins) ||
        !GameMemory::MatchesCode(0x005DD1A0u, required) ||
        !GameMemory::IsReadable(slot, sizeof(*slot)) || !GameMemory::IsReadable(*slot, 0x28u)) return false;
    void* record = Native<void*(CPA_THISCALL*)(void*, unsigned)>(0x005E3980u)(*slot, bin);
    if (!GameMemory::IsReadable(record, 0x1Cu)) return false;
    const int current = Native<int(CPA_THISCALL*)(void*)>(0x005DD1D0u)(record);
    const int target = Native<int(CPA_THISCALL*)(void*)>(0x005DD1A0u)(record);
    return target >= 0 && current >= target;
}

void CPA_FASTCALL Overview(void* screen, void*)
{
    reinterpret_cast<void(CPA_THISCALL*)(void*)>(overviewHook.trampoline)(screen);
    if (!PoliceScreen(screen, "InGameReputationOverview.fng", "SafehouseReputationOverview.fng", 0x14Bu)) return;
    const auto bin = OpponentBin();
    const bool ready = callbacks.warrant(bin, RaceWinsComplete(bin));
    // 52F197 writes the native eligible flag; 55A5E6 consumes it before
    // opening RivalChallenge. Override only frontend eligibility, never save flags.
    game::Field<std::uint8_t>(screen, 0x149u) = ready ? 1u : 0u;
    game::Field<std::uint8_t>(screen, 0x14Au) = 0u;
    const auto name = game::Field<const char*>(screen, kPackage);
    const CFEngPackage package(name);
    auto** managerSlot = Native<void**>(game::address::global::FEngManager);
    if (GameMemory::IsReadable(managerSlot, sizeof(*managerSlot)) &&
        GameMemory::IsReadable(*managerSlot, sizeof(void*)))
    {
        // Same synchronous package event and arguments as 52F3AD/52F441.
        Native<void(CPA_THISCALL*)(void*, std::uint32_t, const char*, int, unsigned)>(0x00516BE0u)(
            *managerSlot, Hash(ready ? "RIVAL_CHALLENGE_ACTIVATED" : "RIVAL_CHALLENGE_DEACTIVATED"),
            name, -4, 255u);
    }
    package.SetObjectVisible(0x55F6AA1Au, ready);
    callbacks.overview(name, OpponentBin());
}

// Eligibility is established on the overview. Once RivalChallenge is open,
// its native Accept/Back and post-race continuation must run without another gate.

void* Grid(void* screen) { return static_cast<std::uint8_t*>(screen) + kGridOffset; }

void* Option(void* screen, unsigned index)
{
    return Native<void*(CPA_THISCALL*)(void*, int)>(0x00588250u)(Grid(screen), static_cast<int>(index));
}

unsigned Selected(void* screen)
{
    const auto selected = game::Field<void*>(screen, kSelected);
    for (unsigned i = 0; i < MilestoneMenuPresentation::Count; ++i)
        if (selected && Option(screen, i) == selected) return i;
    return MilestoneMenuPresentation::Count;
}

std::uint32_t MilestoneIcon(void* screen, unsigned index)
{
    if (index == 1u) return kQuickArrestIcon;
    if (index == 2u) return kHeatIcon;
    const auto package = game::Field<const char*>(screen, kPackage);
    return !lstrcmpiA(package, "InGameMilestones.fng") ? kInGameArrestIcon : kSafehouseArrestIcon;
}

unsigned locationSequence = 0u;

std::uint32_t ResolveMilestoneEvent(void* career, unsigned opponentBin)
{
    if (opponentBin < 1u || opponentBin > 15u || !GameMemory::IsReadable(career, 0x2BCu)) return 0u;
    // City access belongs to the native racer story, not the police sidecar.
    // Lower bins are later in the story. Never borrow a start from a later
    // rival while the racer profile still has that part of the city locked.
    // Resolve on both preview and launch; do not retain profile pointers.
    auto** database = Native<void**>(game::address::global::FrontendDatabase);
    if (!GameMemory::IsReadable(database, sizeof(*database)) ||
        !GameMemory::IsReadable(*database, game::layout::FrontendDatabaseUserProfile + sizeof(void*))) return 0u;
    const auto* profile = game::Field<std::uint8_t*>(*database, game::layout::FrontendDatabaseUserProfile);
    if (!GameMemory::IsReadable(profile, game::layout::UserProfileCurrentBin + 1u) || !profile[0]) return 0u;
    const unsigned storyBin = profile[game::layout::UserProfileCurrentBin];
    if (storyBin > 15u) return 0u; // No regular pursuit starts during the prologue.
    if (opponentBin < storyBin) opponentBin = storyBin;
    // 5DDA70 iterates the career's 0x14-byte records using count +A4,
    // array +A8 and opponent WORD +0A. Collect distinct stock start events
    // from this and earlier rivals; never use a later, locked story tier.
    const auto count = game::Field<unsigned>(career, 0xA4u);
    auto* records = game::Field<std::uint8_t*>(career, 0xA8u);
    if (!count || count > 4096u || !GameMemory::IsReadable(records, count * 0x14u)) return 0u;
    std::vector<std::uint32_t> events;
    for (unsigned i = 0; i < count; ++i)
    {
        auto* record = records + i * 0x14u;
        const auto bin = game::Field<std::uint16_t>(record, 0xAu);
        if (bin < opponentBin || bin > 15u) continue;
        const auto event = Native<std::uint32_t(CPA_THISCALL*)(void*)>(0x005E5640u)(record);
        if (!event || std::find(events.begin(), events.end(), event) != events.end()) continue;
        float position[2]{};
        std::uint32_t district = 0u;
        if (Native<bool(CPA_THISCALL*)(void*, std::uint32_t, float*, std::uint32_t*)>(0x005E44D0u)(
                career, event, position, &district)) events.push_back(event);
    }
    // Advance only after launch: repeated preview refreshes must show the
    // exact event that Enter will use. No native record pointer is retained.
    return events.empty() ? 0u : events[locationSequence % events.size()];
}

void PresentLocation(void* screen)
{
    MilestoneMenuPresentation model;
    const auto index = Selected(screen);
    if (index >= model.Count) return;
    callbacks.present(index, model);
    auto** slot = Native<void**>(0x0091E00Cu);
    if (!GameMemory::IsReadable(slot, sizeof(*slot))) return;
    const auto event = ResolveMilestoneEvent(*slot, model.locationBin);
    if (!event) return;
    float position[2]{};
    std::uint32_t district = 0u;
    // Stock UIMilestones::RefreshMap, 54826A: event -> map coordinates and district.
    if (!Native<bool(CPA_THISCALL*)(void*, std::uint32_t, float*, std::uint32_t*)>(0x005E44D0u)(
            *slot, event, position, &district)) return;
    auto* map = game::Field<void*>(screen, 0xE4u);
    if (GameMemory::IsReadable(map, 0xD0u))
    {
        // Reuse the constructor-owned map and its native interpolation objects.
        // This is 5481E3..548245 followed by 54828A..5482B5, without reading
        // racer-only fields beyond the custom GridMenuOption allocation.
        Native<void(CPA_THISCALL*)(void*, unsigned, void*, unsigned, unsigned)>(0x00546400u)(
            map, 0u, game::Field<void*>(screen, 0xE8u), 0u, 0u);
        game::Field<std::uint8_t>(map, 0xCCu) = 0u;
        auto* zoom = static_cast<std::uint8_t*>(map) + 0x1Cu;
        using SetDestination = void(CPA_THISCALL*)(void*, const float*);
        const auto setDestination = Native<SetDestination>(0x00651550u);
        const float full[2] = {1.0f, 1.0f};
        setDestination(zoom, full);
        for (const auto axis : {0u, 0x2Cu})
        {
            game::Field<float>(zoom, axis) = game::Field<float>(zoom, axis + 8u);
            game::Field<float>(zoom, axis + 4u) = game::Field<float>(zoom, axis + 12u);
            game::Field<std::uint16_t>(zoom, axis + 0x28u) = 0u;
        }
        setDestination(static_cast<std::uint8_t*>(map) + 0x74u, position);
        const float close[2] = {0.27f, 0.27f};
        setDestination(zoom, close);
    }
    const auto name = game::Field<const char*>(screen, kPackage);
    auto* label = Native<void*(CPA_CDECL*)(const char*, std::uint32_t)>(
        game::address::function::FEngFindObject)(name, 0xAF51DD73u);
    if (label) Native<void(CPA_CDECL*)(void*, std::uint32_t)>(0x00514E20u)(label, district);
}

void Present(void* screen)
{
    MilestoneMenuPresentation model;
    const auto index = Selected(screen);
    callbacks.present(index, model);
    const CFEngPackage package(game::Field<const char*>(screen, kPackage));
    // Stock grid renderer owns icons, focus, scrolling and mouse hit testing.
    // It consumes only the native base option (18 bytes), not career events.
    Native<void(CPA_THISCALL*)(void*)>(0x00593910u)(Grid(screen));
    package.SetLiteralTextNode(0xB5117FDEu, model.title);
    package.SetLiteralTextNode(0xCFA23A2Du, model.title);
    package.SetLiteralTextNode(0x028049D6u, model.description);
    package.SetLiteralTextNode(0xB8B17C4Cu, ""); // Stock "Bounty reward:" label.
    package.SetLiteralTextNode(0xB21D69BDu, model.status);
    package.SetLiteralTextNode(0xF91A59F6u, model.progress);
    package.SetLiteralTextNode(0xB514E2D8u, "");
    char number[24]{};
    std::snprintf(number, sizeof(number), "%u", index < model.Count ? index + 1u : 0u);
    package.SetLiteralTextNode(0x5A856A34u, number);
    package.SetLiteralTextNode(0x2D4D22C8u, "5");
    // The stock renderer sets these badges from racer event flags. Resolve
    // them by package each time; no FEng object survives this callback.
    for (unsigned i = 0; i < 9u; ++i)
    {
        char name[32]{};
        std::snprintf(name, sizeof(name), "MEDAL_THUMB_%u", i + 1u);
        const auto hash = Hash(name);
        // 52FF51 selects CHECK for completion; 52FEEC selects LOCK.
        Native<void(CPA_CDECL*)(const char*, std::uint32_t, std::uint32_t)>(0x00527EE0u)(
            package.GetName(), hash, 0x028FEADDu);
        package.SetObjectVisible(hash, i < model.Count && model.completed[i]);
    }
    if (index < model.Count)
        Native<void(CPA_CDECL*)(const char*, std::uint32_t, std::uint32_t)>(0x00527EE0u)(
            package.GetName(), 0xF97EC5D5u, MilestoneIcon(screen, index));
}

void CPA_FASTCALL Build(void* screen, void*)
{
    if (!Active(screen))
    {
        reinterpret_cast<void(CPA_THISCALL*)(void*)>(buildHook.trampoline)(screen);
        return;
    }
    Native<void(CPA_THISCALL*)(void*)>(0x00593880u)(Grid(screen));
    // Base GridMenuOption: constructor 5881C0 takes icon and language hashes;
    // native deleting destructor 51D2B0 frees with the game's allocator.
    for (unsigned i = 0; i < MilestoneMenuPresentation::Count; ++i)
    {
        void* option = Native<void*(CPA_CDECL*)(std::size_t)>(0x00652AD0u)(0x18u);
        if (!option) break; // Never pass null to the intrusive native list.
        Native<void*(CPA_THISCALL*)(void*, std::uint32_t, std::uint32_t)>(0x005881C0u)(option, MilestoneIcon(screen, i), 0u);
        Native<void(CPA_THISCALL*)(void*, void*)>(0x0059BD30u)(Grid(screen), option);
    }
    game::Field<std::uint32_t>(screen, 0x54u) = 0xB5117FDEu;
    Native<void(CPA_THISCALL*)(void*, int)>(0x00593560u)(Grid(screen), 0);
    Present(screen);
    PresentLocation(screen);
}

void CPA_FASTCALL RefreshMap(void* screen, void*)
{
    if (Active(screen)) { Present(screen); PresentLocation(screen); return; }
    reinterpret_cast<void(CPA_THISCALL*)(void*)>(mapHook.trampoline)(screen);
}

void CPA_FASTCALL RefreshGrid(void* grid, void*)
{
    auto* screen = static_cast<std::uint8_t*>(grid) - kGridOffset;
    if (Active(screen)) { Present(screen); return; }
    reinterpret_cast<void(CPA_THISCALL*)(void*)>(gridHook.trampoline)(grid);
}

void CPA_FASTCALL Notify(void* screen, void*, std::uint32_t message, void* object,
                         std::uint32_t param1, std::uint32_t param2)
{
    using NotifyFn = void(CPA_THISCALL*)(void*, std::uint32_t, void*, std::uint32_t, std::uint32_t);
    if (!Active(screen) || message == game::feng_message::PadBack)
    {
        reinterpret_cast<NotifyFn>(notifyHook.trampoline)(screen, message, object, param1, param2);
        return; // Back can destroy the screen synchronously.
    }
    if (message == game::feng_message::ButtonPressed || message == game::feng_message::PadAccept ||
        message == kConfirm || message == kLaunch)
    {
        const auto index = Selected(screen);
        if (index < MilestoneMenuPresentation::Count &&
            callbacks.select(index, game::Field<const char*>(screen, kPackage))) return;
        Present(screen);
        return;
    }
    // Stock UIMilestones::Notify also dereferences racer-specific options.
    // Only its GridMenu base receives navigation/mouse/animation messages.
    const auto previous = Selected(screen);
    Native<NotifyFn>(0x005A58B0u)(screen, message, object, param1, param2);
    Present(screen);
    if (Selected(screen) != previous) PresentLocation(screen);
    if (message == 0xC98356BAu)
    {
        // UIMilestones::Notify 552311 also ticks/draws the embedded map.
        auto* map = game::Field<void*>(screen, 0xE4u);
        if (GameMemory::IsReadable(map, 0xD0u))
            Native<void(CPA_THISCALL*)(void*)>(0x00510C70u)(map);
    }
}
} // namespace

void SetPoliceOverviewChecks(const char* package, bool milestonesComplete, bool experienceComplete)
{
    if (!installed || !package) return;
    // Same checkmark animations as UIMilestones overview at 52EF48..52F0CA.
    // Replace both outcomes: a native completion must also be cleared.
    const auto animate = Native<void(CPA_CDECL*)(const char*, std::uint32_t, std::uint32_t, bool)>(0x00524920u);
    // The race-win check remains native, matching the RaceSheet completion flags.
    animate(package, 0x4C3B1537u, milestonesComplete ? 0xE6361F46u : 0x0016A259u, true);
    animate(package, 0x4C3B1538u, experienceComplete ? 0xE6361F46u : 0x0016A259u, true);
}

bool LaunchMilestonePursuit(const char* package, unsigned opponentBin)
{
    auto** slot = Native<void**>(0x0091E00Cu);
    if (!installed || !GameMemory::IsReadable(slot, sizeof(*slot))) return false;
    const auto event = ResolveMilestoneEvent(*slot, opponentBin);
    if (!LaunchPolicePursuitEvent(package, event)) return false;
    ++locationSequence;
    return true;
}

bool LaunchPolicePursuitEvent(const char* package, std::uint32_t event)
{
    if (!installed || !package || !event) return false;
    const bool inGame = !lstrcmpiA(package, "InGameMilestones.fng") || !lstrcmpiA(package, "InGameBounty.fng");
    if (!inGame && lstrcmpiA(package, "SafehouseMilestones.fng") && lstrcmpiA(package, "SafehouseBounty.fng")) return false;
    auto** slot = Native<void**>(0x0091E00Cu);
    if (!GameMemory::IsReadable(slot, sizeof(*slot)) || !GameMemory::IsReadable(*slot, 0x2BCu)) return false;
    auto* career = *slot;
    if (inGame)
    {
        // Same relocation as stock Yes (5522B8), but do not start a racer
        // pursuit against the police player. Gameplay joins a suspect instead.
        if (!Native<bool(CPA_THISCALL*)(void*, std::uint32_t, bool)>(0x005EBC80u)(career, event, false))
            return false;
        // Native resume event: allocator queues storage, ctor writes type 10.
        auto* resume = Native<void*(CPA_CDECL*)(unsigned)>(0x00627400u)(8u);
        if (resume) Native<void*(CPA_THISCALL*)(void*)>(0x006242F0u)(resume);
    }
    else
    {
        // Safehouse branch of 5522D2; leave the racer profile/bin untouched.
        game::Field<std::uint32_t>(career, 0x11Cu) = event;
        game::Field<std::uint8_t>(career, 0x111u) = 0u;
        game::Field<std::uint32_t>(career, 0x114u) = 0u;
        Native<void(CPA_CDECL*)()>(0x0056C5B0u)();
    }
    return true;
}

bool InstallMilestoneMenu(const MilestoneMenuCallbacks& value)
{
    if (installed) return true;
    if (!GameMemory::MatchesCode(kMilestoneHudTick, kMilestoneHudBytes, sizeof(kMilestoneHudBytes))) return false;
    if (!value.active || !value.present || !value.select || !value.warrant || !value.overview || !value.bounty) return false;
    // Validate all detours before changing any entry point.
    if (!GameMemory::MatchesCode(kNotify, kNotifyBytes, sizeof(kNotifyBytes)) ||
        !GameMemory::MatchesCode(kBuild, kBuildBytes, sizeof(kBuildBytes)) ||
        !GameMemory::MatchesCode(kMapRefresh, kMapBytes, sizeof(kMapBytes)) ||
        !GameMemory::MatchesCode(kGridRefresh, kGridBytes, sizeof(kGridBytes)) ||
        !GameMemory::MatchesCode(kOverview, kOverviewBytes, sizeof(kOverviewBytes))) return false;
    constexpr std::uint8_t optionCtor[] = {0x8B, 0x54, 0x24, 0x08, 0x8B, 0xC1};
    constexpr std::uint8_t addOption[] = {0x57, 0x8B, 0x7C, 0x24, 0x08, 0x85, 0xFF};
    constexpr std::uint8_t sendMessage[] = {0x8B, 0x44, 0x24, 0x08, 0x85, 0xC0, 0x57, 0x8B, 0xF9};
    if (!GameMemory::MatchesCode(0x005881C0u, optionCtor, sizeof(optionCtor)) ||
        !GameMemory::MatchesCode(0x0059BD30u, addOption, sizeof(addOption)) ||
        !GameMemory::MatchesCode(0x00516BE0u, sendMessage, sizeof(sendMessage))) return false;
    constexpr std::uint8_t mapLocation[] = {0x6A, 0xFF, 0x68, 0x28, 0x51, 0x87, 0x00};
    constexpr std::uint8_t mapSetup[] = {0x8B, 0x44, 0x24, 0x10, 0x56, 0x8B, 0xF1};
    constexpr std::uint8_t mapTick[] = {0xA1, 0xBC, 0x59, 0x92, 0x00, 0x56};
    constexpr std::uint8_t mapDestination[] = {0x8B, 0x44, 0x24, 0x04, 0xD9, 0x40, 0x04};
    constexpr std::uint8_t districtText[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0};
    constexpr std::uint8_t animation[] = {0x8B, 0x44, 0x24, 0x04, 0x85, 0xC0};
    if (!GameMemory::MatchesCode(0x00524920u, animation, sizeof(animation))) return false;
    if (!GameMemory::MatchesCode(0x005E44D0u, mapLocation, sizeof(mapLocation)) ||
        !GameMemory::MatchesCode(0x00546400u, mapSetup, sizeof(mapSetup)) ||
        !GameMemory::MatchesCode(0x00510C70u, mapTick, sizeof(mapTick)) ||
        !GameMemory::MatchesCode(0x00651550u, mapDestination, sizeof(mapDestination)) ||
        !GameMemory::MatchesCode(0x00514E20u, districtText, sizeof(districtText))) return false;
    constexpr std::uint8_t firstMilestone[] = {0x8B, 0x44, 0x24, 0x08, 0x8B, 0x54, 0x24, 0x04};
    constexpr std::uint8_t resolveEvent[] = {0x6A, 0xFF, 0x68, 0x38, 0x52, 0x87, 0x00};
    constexpr std::uint8_t eventAllocator[] = {0x8B, 0x54, 0x24, 0x04, 0x8B, 0x0D, 0x90, 0x03, 0x92, 0x00};
    constexpr std::uint8_t leaveSafehouse[] = {0x83, 0x3D, 0x90, 0x5E, 0x92, 0x00, 0x03};
    constexpr std::uint8_t resumeCtor[] = {0x8B, 0xC1, 0xC7, 0x40, 0x04, 0x10, 0x00, 0x00, 0x00};
    if (!GameMemory::MatchesCode(0x005E46D0u, firstMilestone, sizeof(firstMilestone)) ||
        !GameMemory::MatchesCode(0x005E5640u, resolveEvent, sizeof(resolveEvent)) ||
        !GameMemory::MatchesCode(0x005EBC80u, kNotifyBytes, sizeof(kNotifyBytes)) ||
        !GameMemory::MatchesCode(0x006242F0u, resumeCtor, sizeof(resumeCtor)) ||
        !GameMemory::MatchesCode(0x00627400u, eventAllocator, sizeof(eventAllocator)) ||
        !GameMemory::MatchesCode(0x0056C5B0u, leaveSafehouse, sizeof(leaveSafehouse))) return false;
    constexpr std::uint8_t bountyEvent[] = {0x8B, 0x44, 0x24, 0x04, 0x3B, 0x81, 0xB4, 0x00, 0x00, 0x00};
    if (!GameMemory::MatchesCode(0x005DDB00u, bountyEvent, sizeof(bountyEvent)) ||
        !GameMemory::MatchesCode(0x00552570u, kNotifyBytes, sizeof(kNotifyBytes))) return false;
    callbacks = value;
    if (bountyNotifyHook.Attach(0x00552570u, reinterpret_cast<const void*>(&BountyNotify), kNotifyBytes, sizeof(kNotifyBytes)) &&
        notifyHook.Attach(kNotify, reinterpret_cast<const void*>(&Notify), kNotifyBytes, sizeof(kNotifyBytes)) &&
        gridHook.Attach(kGridRefresh, reinterpret_cast<const void*>(&RefreshGrid), kGridBytes, sizeof(kGridBytes)) &&
        mapHook.Attach(kMapRefresh, reinterpret_cast<const void*>(&RefreshMap), kMapBytes, sizeof(kMapBytes)) &&
        buildHook.Attach(kBuild, reinterpret_cast<const void*>(&Build), kBuildBytes, sizeof(kBuildBytes)) &&
        overviewHook.Attach(kOverview, reinterpret_cast<const void*>(&Overview), kOverviewBytes, sizeof(kOverviewBytes)) &&
        milestoneHudHook.Attach(kMilestoneHudTick, reinterpret_cast<const void*>(&MilestoneHudTick),
                                kMilestoneHudBytes, sizeof(kMilestoneHudBytes)))
    {
        installed = true;
        return true;
    }
    milestoneHudHook.Restore();
    bountyNotifyHook.Restore();
    overviewHook.Restore();
    buildHook.Restore(); mapHook.Restore(); gridHook.Restore(); notifyHook.Restore();
    return false;
}
} // namespace cpa::nfs
