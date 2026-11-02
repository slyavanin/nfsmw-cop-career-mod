#include "game/game.hpp"
#include <NFSMODSDK/Game.MW05/Frontend/FrontendScreen.h>
#include "career/frontend/milestone_menu.hpp"
#include <NFSMODSDK/Game.MW05/Career/UiMilestones.h>
#include <NFSMODSDK/Game.MW05/Career/CareerScreens.h>
#include <NFSMODSDK/Game.MW05/Career/Milestone.h>
#include <NFSMODSDK/Game.MW05/Career/RaceBin.h>
#include <NFSMODSDK/Game.MW05/Career/GameManager.h>
#include <NFSMODSDK/Game.MW05/Career/MilestoneMenuAbi.h>
#include <NFSMODSDK/Game.MW05/Resource/StringHash.h>

#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Frontend/FEngPackage.h>
#include <NFSMODSDK/Game.MW05/MW05.h>

#include <cstdio>
#include <cstring>

namespace cpa::nfs
{
namespace
{
using Profile = mw05::abi::MilestoneMenu;
// speed.exe SHA256 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
// UIMilestones: factory 571440 -> constructor 55A9A0, size EC.
// Primary Notify 551F80 takes ECX + four stack arguments (ret 10).
// Its secondary grid at +2C forwards through 55AC90. Build 552440,
// selection/map refresh 5481C0 and grid refresh 52FB70 take only ECX.
// Police launch resolves a native milestone location without passing custom
// grid options to the stock racer-specific Notify implementation.
// Arrest textures belong to different resource lifetimes: FrontB is not
// resident during driving, while InGameA supplies the HUD handcuffs.

FunctionDetour notifyHook, buildHook, mapHook, gridHook;
FunctionDetour overviewHook, bountyNotifyHook;
FunctionDetour milestoneHudHook;

MilestoneMenuCallbacks callbacks;
bool installed = false;

template <class T>
T ResolveNativeAddress(std::uintptr_t address)
{
    return reinterpret_cast<T>(GameMemory::Rebase(address));
}

void NFSMOD_FASTCALL OnMilestoneHudTick(void* widget, void*, unsigned argument)
{
    // Native HudMilestones::Update has one stack argument (ret 4). Its
    // no-local-offender branch at 59FC0F starts the OUT animation every time
    // our police HUD has selected IN. Only one writer may own this subtree.
    if (installed && callbacks.active())
    {
        return;
    }
    reinterpret_cast<void(NFSMOD_THISCALL*)(void*, unsigned)>(milestoneHudHook.trampoline)(widget, argument);
}

bool IsActive(void* screen)
{
    if (!installed || !callbacks.active() || !GameMemory::IsReadable(screen, Profile::ScreenExtent))
    {
        return false;
    }
    const auto name = FrontendScreen(static_cast<native::FrontendScreen*>(screen)).GetPackageName();
    return (GameMemory::IsReadable(name, sizeof("InGameMilestones.fng")) && !lstrcmpiA(name, "InGameMilestones.fng")) ||
           (GameMemory::IsReadable(name, sizeof("SafehouseMilestones.fng")) && !lstrcmpiA(
                name,
                "SafehouseMilestones.fng"
            ));
}

bool IsPoliceScreen(void* screen, const char* inGame, const char* safehouse, std::size_t size)
{
    if (!installed || !callbacks.active() || !GameMemory::IsReadable(screen, size))
    {
        return false;
    }
    const auto name = FrontendScreen(static_cast<native::FrontendScreen*>(screen)).GetPackageName();
    return (GameMemory::IsReadable(name, std::strlen(inGame) + 1u) && !lstrcmpiA(name, inGame)) || (
               GameMemory::IsReadable(name, std::strlen(safehouse) + 1u) && !lstrcmpiA(name, safehouse));
}

void NFSMOD_FASTCALL OnBountyNotify(
    void* screen,
    void*,
    std::uint32_t message,
    void* object,
    std::uint32_t param1,
    std::uint32_t param2
)
{
    if (g_pGame->pUI->pDialogs->HandleResponse(
            FrontendScreen(reinterpret_cast<native::FrontendScreen*>(screen)).GetPackageName(),
            screen, message)) return;

    if (IsPoliceScreen(screen, "InGameBounty.fng", "SafehouseBounty.fng", Profile::BountyScreenExtent) && (
            message == Profile::Accept || message == Profile::Confirm || message == Profile::Launch))
    {
        // Same selected event lookup as native RefreshMap 548386..548393.
        const BountyScreen view(static_cast<native::BountyScreen*>(screen));
        const auto option = view.GetSelectedOption();
        if (option.IsLocked())
        {
            return;
        }
        const auto event = GManager::Get().GetBountyEvent(option.GetEventIndex());
        if (event)
        {
            callbacks.bounty(view.GetPackageName(), event);
        }
        return; // Launch may destroy this screen; no native offender path.
    }
    using NotifyFn = void(NFSMOD_THISCALL*)(void*, std::uint32_t, void*, std::uint32_t, std::uint32_t);
    reinterpret_cast<NotifyFn>(bountyNotifyHook.trampoline)(screen, message, object, param1, param2);
}

unsigned GetOpponentBin()
{
    const auto* value = ResolveNativeAddress<const unsigned*>(Profile::OpponentBin);
    return GameMemory::IsReadable(value, sizeof(*value)) ? *value : 0u;
}

void NFSMOD_FASTCALL ShowOverview(void* screen, void*)
{
    reinterpret_cast<void(NFSMOD_THISCALL*)(void*)>(overviewHook.trampoline)(screen);
    if (!IsPoliceScreen(
        screen,
        "InGameReputationOverview.fng",
        "SafehouseReputationOverview.fng",
        Profile::OverviewExtent
    ))
    {
        return;
    }
    const auto bin = GetOpponentBin();
    const bool ready = callbacks.warrant(bin, GRaceBin::Find(bin).AreRaceWinsComplete());
    // 52F197 writes the native eligible flag; 55A5E6 consumes it before
    // opening RivalChallenge. Override only frontend eligibility, never save flags.
    const ReputationOverview view(static_cast<native::ReputationOverview*>(screen));
    view.SetChallengeEligibility(ready);
    const auto name = view.GetPackageName();
    const CFEngPackage package(name);
    auto** managerSlot = ResolveNativeAddress<void**>(mw05::address::global::FEngManager);
    if (GameMemory::IsReadable(managerSlot, sizeof(*managerSlot)) &&
        GameMemory::IsReadable(*managerSlot, sizeof(void*)))
    {
        // Same synchronous package event and arguments as 52F3AD/52F441.
        ResolveNativeAddress<void(NFSMOD_THISCALL*)(void*, std::uint32_t, const char*, int, unsigned)>(Profile::SendPackageMessage)(
            *managerSlot,
            StringHash::Calculate(ready ? "RIVAL_CHALLENGE_ACTIVATED" : "RIVAL_CHALLENGE_DEACTIVATED"),
            name,
            -4,
            255u
        );
    }
    package.SetObjectVisible(Profile::ChallengeGroup, ready);
    callbacks.overview(name, GetOpponentBin());
}

// Eligibility is established on the overview. Once RivalChallenge is open,
// its native Accept/Back and post-race continuation must run without another gate.

unsigned GetSelected(void* screen)
{
    return UIMilestones(reinterpret_cast<native::UIMilestones*>(screen)).GetSelectedIndex(callbacks.count);
}

std::uint32_t ResolveMilestoneIcon(void* screen, MilestoneIcon icon)
{
    if (icon == MilestoneIcon::QuickArrest)
    {
        return Profile::QuickArrestIcon;
    }
    if (icon == MilestoneIcon::Heat)
    {
        return Profile::HeatIcon;
    }
    if (icon == MilestoneIcon::Completed)
    {
        return Profile::CompletedIcon;
    }
    const auto package = UIMilestones(reinterpret_cast<native::UIMilestones*>(screen)).GetPackageName();
    return !lstrcmpiA(package, "InGameMilestones.fng") ? Profile::InGameArrestIcon : Profile::SafehouseArrestIcon;
}

void PresentLocation(void* screen)
{
    MilestoneMenuPresentation model;
    const auto index = GetSelected(screen);
    if (index >= callbacks.count)
    {
        return;
    }
    callbacks.present(index, model);
    const auto event = callbacks.location(model.locationBin);
    if (!event)
    {
        return;
    }
    float position[2]{};
    std::uint32_t district = 0u;
    // Stock UIMilestones::RefreshMap, 54826A: event -> coordinates/district.
    if (!GManager::Get().GetEventMapLocation(event, position, district))
    {
        return;
    }
    const UIMilestones view(static_cast<native::UIMilestones*>(screen));
    const auto map = view.GetMap();
    if (map.IsValid())
    {
        map.Setup(view.GetMapResource());
        const float full[2] = {1.0f, 1.0f};
        map.GetZoom().SetDestination(full);
        map.GetZoom().SnapToDestination();
        map.GetPosition().SetDestination(position);
        const float close[2] = {0.27f, 0.27f};
        map.GetZoom().SetDestination(close);
    }
    const auto name = UIMilestones(reinterpret_cast<native::UIMilestones*>(screen)).GetPackageName();
    auto* label = ResolveNativeAddress<void*(NFSMOD_CDECL*)(const char*, std::uint32_t)>(mw05::address::function::FEngFindObject)(
        name,
        Profile::DistrictLabel
    );
    if (label)
    {
        ResolveNativeAddress<void(NFSMOD_CDECL*)(void*, std::uint32_t)>(Profile::SetDistrictText)(label, district);
    }
}

void Present(void* screen)
{
    MilestoneMenuPresentation model;
    const auto index = GetSelected(screen);
    callbacks.present(index, model);
    const CFEngPackage package(UIMilestones(reinterpret_cast<native::UIMilestones*>(screen)).GetPackageName());
    // Stock grid renderer owns icons, focus, scrolling and mouse hit testing.
    // It consumes only the native base option (18 bytes), not career events.
    UIMilestones(reinterpret_cast<native::UIMilestones*>(screen)).GetGrid().Refresh();
    package.SetLiteralTextNode(Profile::Title, model.title);
    package.SetLiteralTextNode(Profile::TitleShadow, model.title);
    package.SetLiteralTextNode(Profile::Description, model.description);
    package.SetLiteralTextNode(Profile::RewardLabel, ""); // Stock "Bounty reward:" label.
    package.SetLiteralTextNode(Profile::Status, model.status);
    package.SetLiteralTextNode(Profile::Progress, model.progress);
    package.SetLiteralTextNode(Profile::SecondaryStatus, "");
    char number[24]{};
    std::snprintf(number, sizeof(number), "%u", index < callbacks.count ? index + 1u : 0u);
    package.SetLiteralTextNode(Profile::CompletedCount, number);
    std::snprintf(number, sizeof(number), "%u", callbacks.count);
    package.SetLiteralTextNode(Profile::RequiredCount, number);
    // The stock renderer sets these badges from racer event flags. Resolve
    // them by package each time; no FEng object survives this callback.
    for (unsigned i = 0; i < MilestoneMenuPresentation::Capacity; ++i)
    {
        char name[32]{};
        std::snprintf(name, sizeof(name), "MEDAL_THUMB_%u", i + 1u);
        const auto hash = StringHash::Calculate(name);
        // 52FF51 selects CHECK for completion; 52FEEC selects LOCK.
        package.SetTextureNode(hash, Profile::CompletedIcon);
        package.SetObjectVisible(hash, i < callbacks.count && model.completed[i]);
    }
    if (index < callbacks.count)
    {
        package.SetTextureNode(Profile::SelectedIcon, ResolveMilestoneIcon(screen, model.icon));
    }
}

void NFSMOD_FASTCALL Build(void* screen, void*)
{
    if (!IsActive(screen))
    {
        reinterpret_cast<void(NFSMOD_THISCALL*)(void*)>(buildHook.trampoline)(screen);
        return;
    }
    UIMilestones(reinterpret_cast<native::UIMilestones*>(screen)).GetGrid().Clear();
    // Base GridMenuOption: constructor 5881C0 takes icon and language hashes;
    // native deleting destructor 51D2B0 frees with the game's allocator.
    for (unsigned i = 0; i < callbacks.count; ++i)
    {
        MilestoneMenuPresentation model;
        callbacks.present(i, model);
        const auto option = g_pGame->pUI->pControls->CreateGridMenuOption(ResolveMilestoneIcon(screen, model.icon), 0u);
        if (!option.GetNativeObject())
        {
            break;
        }
        UIMilestones(reinterpret_cast<native::UIMilestones*>(screen)).GetGrid().AddOption(option);
    }
    UIMilestones(reinterpret_cast<native::UIMilestones*>(screen)).SetTitleObject(Profile::Title);
    UIMilestones(reinterpret_cast<native::UIMilestones*>(screen)).GetGrid().Select(0);
    Present(screen);
    PresentLocation(screen);
}

void NFSMOD_FASTCALL RefreshMap(void* screen, void*)
{
    if (IsActive(screen))
    {
        Present(screen);
        PresentLocation(screen);
        return;
    }
    reinterpret_cast<void(NFSMOD_THISCALL*)(void*)>(mapHook.trampoline)(screen);
}

void NFSMOD_FASTCALL RefreshGrid(void* grid, void*)
{
    auto* screen = UIMilestones::CreateFromGrid(static_cast<native::GridMenu*>(grid)).GetNativeObject();
    if (IsActive(screen))
    {
        Present(screen);
        return;
    }
    reinterpret_cast<void(NFSMOD_THISCALL*)(void*)>(gridHook.trampoline)(grid);
}

void NFSMOD_FASTCALL Notify(
    void* screen,
    void*,
    std::uint32_t message,
    void* object,
    std::uint32_t param1,
    std::uint32_t param2
)
{
    if (g_pGame->pUI->pDialogs->HandleResponse(
            FrontendScreen(reinterpret_cast<native::FrontendScreen*>(screen)).GetPackageName(),
            screen, message)) return;

    using NotifyFn = void(NFSMOD_THISCALL*)(void*, std::uint32_t, void*, std::uint32_t, std::uint32_t);
    if (!IsActive(screen) || message == mw05::feng_message::PadBack)
    {
        reinterpret_cast<NotifyFn>(notifyHook.trampoline)(screen, message, object, param1, param2);
        return; // Back can destroy the screen synchronously.
    }
    if (message == mw05::feng_message::ButtonPressed || message == mw05::feng_message::PadAccept || message ==
        Profile::Confirm || message == Profile::Launch)
    {
        const auto index = GetSelected(screen);
        if (index < callbacks.count && callbacks.select(
                index,
                UIMilestones(reinterpret_cast<native::UIMilestones*>(screen)).GetPackageName()
            ))
        {
            return;
        }
        Present(screen);
        return;
    }
    // Stock UIMilestones::Notify also dereferences racer-specific options.
    // Only its GridMenu base receives navigation/mouse/animation messages.
    const auto previous = GetSelected(screen);
    UIMilestones(reinterpret_cast<native::UIMilestones*>(screen)).NotifyGrid(message, object, param1, param2);
    Present(screen);
    if (GetSelected(screen) != previous)
    {
        PresentLocation(screen);
    }
    if (message == Profile::UpdateMessage)
    {
        // UIMilestones::Notify 552311 also ticks/draws the embedded map.
        UIMilestones(reinterpret_cast<native::UIMilestones*>(screen)).GetMap().Update();
    }
}
} // namespace

std::uint32_t GetInGameMilestoneIcon(MilestoneIcon icon)
{
    switch (icon)
    {
    case MilestoneIcon::Arrest:
        return Profile::InGameArrestIcon;
    case MilestoneIcon::QuickArrest:
        return Profile::QuickArrestIcon;
    case MilestoneIcon::Heat:
        return Profile::HeatIcon;
    case MilestoneIcon::Completed:
        return Profile::CompletedIcon;
    }
    return 0;
}

void MilestoneOverviewScreen::SetMilestones(const char* title, unsigned completed, unsigned required) const
{
    using Overview = mw05::abi::MilestoneOverview;
    const CFEngPackage package(m_package);
    package.SetLiteralTextNode(Overview::Title, title);
    char value[96]{};
    std::snprintf(value, sizeof(value), "%u", completed);
    package.SetLiteralTextNode(Overview::Completed, value);
    std::snprintf(value, sizeof(value), "%u", required);
    package.SetLiteralTextNode(Overview::Required, value);
}

void MilestoneOverviewScreen::SetExperience(const char* label, std::uint32_t current, std::uint32_t required) const
{
    using Overview = mw05::abi::MilestoneOverview;
    const CFEngPackage package(m_package);
    char value[96]{};
    std::snprintf(value, sizeof(value), "%lu XP", static_cast<unsigned long>(current));
    package.SetLiteralTextNode(Overview::CurrentExperience, value);
    std::snprintf(value, sizeof(value), "%lu XP", static_cast<unsigned long>(required));
    package.SetLiteralTextNode(Overview::RequiredExperience, value);
    for (const auto hash : Overview::ExperienceLabels)
    {
        package.SetLiteralTextNode(hash, label);
    }
    std::snprintf(value, sizeof(value), "%s: %lu", label, static_cast<unsigned long>(current));
    constexpr float headerWidth = 240.0f;
    for (const auto hash : {Overview::Header, Overview::InGameHeader})
    {
        package.SetLiteralTextNode(hash, value);
        package.FitTextWidth(hash, headerWidth, 1.0f);
    }
}

void MilestoneOverviewScreen::SetChecks(bool milestonesComplete, bool experienceComplete) const
{
    if (!installed || !m_package)
    {
        return;
    }
    // Same checkmark animations as UIMilestones overview at 52EF48..52F0CA.
    // Replace both outcomes: a native completion must also be cleared.
    const CFEngPackage screen(m_package);
    // The race-win check remains native, matching the RaceSheet completion flags.
    screen.AnimateObject(
        Profile::MilestoneCheck,
        milestonesComplete ? Profile::CheckComplete : Profile::CheckIncomplete,
        true
    );
    screen.AnimateObject(
        Profile::ExperienceCheck,
        experienceComplete ? Profile::CheckComplete : Profile::CheckIncomplete,
        true
    );
}

bool LaunchPursuitLocation(const char* package, std::uint32_t event)
{
    if (!installed || !package || !event)
    {
        return false;
    }
    const bool inGame = !lstrcmpiA(package, "InGameMilestones.fng") || !lstrcmpiA(package, "InGameBounty.fng");
    if (!inGame && lstrcmpiA(package, "SafehouseMilestones.fng") && lstrcmpiA(package, "SafehouseBounty.fng"))
    {
        return false;
    }
    const auto career = GManager::Get();
    if (inGame)
    {
        // Same relocation as stock Yes (5522B8), but do not start a racer
        // pursuit against the police player. Gameplay joins a suspect instead.
        if (!career.RelocateToEvent(event, false))
        {
            return false;
        }
        // Native resume event: allocator queues storage, ctor writes type 10.
        auto* resume = ResolveNativeAddress<void*(NFSMOD_CDECL*)(unsigned)>(Profile::AllocateEvent)(8u);
        if (resume)
        {
            ResolveNativeAddress<void*(NFSMOD_THISCALL*)(void*)>(Profile::ConstructResumeEvent)(resume);
        }
    }
    else
    {
        // Safehouse branch of 5522D2; leave the racer profile/bin untouched.
        if (!career.PrepareFreeRoamFromSafehouse(event))
        {
            return false;
        }
        ResolveNativeAddress<void(NFSMOD_CDECL*)()>(Profile::LeaveSafehouse)();
    }
    return true;
}

bool InstallMilestoneMenu(const MilestoneMenuCallbacks& value)
{
    if (installed)
    {
        return true;
    }
    if (!GameMemory::MatchesCode(
        Profile::MilestoneHudTick,
        Profile::MilestoneHudTickSignature,
        sizeof(Profile::MilestoneHudTickSignature)
    ))
    {
        return false;
    }
    if (!value.active || !value.present || !value.select || !value.warrant || !value.overview || !value.bounty || !value
        .location || !value.count || value.count > MilestoneMenuPresentation::Capacity)
    {
        return false;
    }
    // Validate all detours before changing any entry point.
    if (!GameMemory::MatchesCode(Profile::Notify, Profile::NotifySignature, sizeof(Profile::NotifySignature)) || !
        GameMemory::MatchesCode(Profile::Build, Profile::BuildSignature, sizeof(Profile::BuildSignature)) || !
        GameMemory::MatchesCode(Profile::MapRefresh, Profile::MapRefreshSignature, sizeof(Profile::MapRefreshSignature))
        || !GameMemory::MatchesCode(
            Profile::GridRefresh,
            Profile::GridRefreshSignature,
            sizeof(Profile::GridRefreshSignature)
        ) || !GameMemory::MatchesCode(
            Profile::Overview,
            Profile::OverviewSignature,
            sizeof(Profile::OverviewSignature)
        ))
    {
        return false;
    }

    if (!GameMemory::MatchesCode(
            Profile::ConstructOption,
            Profile::ConstructOptionSignature,
            sizeof(Profile::ConstructOptionSignature)
        ) || !GameMemory::MatchesCode(
            Profile::AddOption,
            Profile::AddOptionSignature,
            sizeof(Profile::AddOptionSignature)
        ) || !GameMemory::MatchesCode(
            Profile::SendPackageMessage,
            Profile::SendPackageMessageSignature,
            sizeof(Profile::SendPackageMessageSignature)
        ))
    {
        return false;
    }

    if (!GameMemory::MatchesCode(Profile::Animate, Profile::AnimateSignature, sizeof(Profile::AnimateSignature)))
    {
        return false;
    }
    if (!GameMemory::MatchesCode(
            Profile::EventMapLocation,
            Profile::EventMapLocationSignature,
            sizeof(Profile::EventMapLocationSignature)
        ) || !GameMemory::MatchesCode(Profile::SetupMap, Profile::SetupMapSignature, sizeof(Profile::SetupMapSignature))
        || !GameMemory::MatchesCode(
            Profile::UpdateMap,
            Profile::UpdateMapSignature,
            sizeof(Profile::UpdateMapSignature)
        ) || !GameMemory::MatchesCode(
            Profile::SetMapDestination,
            Profile::SetMapDestinationSignature,
            sizeof(Profile::SetMapDestinationSignature)
        ) || !GameMemory::MatchesCode(
            Profile::SetDistrictText,
            Profile::SetDistrictTextSignature,
            sizeof(Profile::SetDistrictTextSignature)
        ))
    {
        return false;
    }

    if (!GameMemory::MatchesCode(
            Profile::FirstMilestone,
            Profile::FirstMilestoneSignature,
            sizeof(Profile::FirstMilestoneSignature)
        ) || !GameMemory::MatchesCode(
            Profile::MilestoneEvent,
            Profile::MilestoneEventSignature,
            sizeof(Profile::MilestoneEventSignature)
        ) || !GameMemory::MatchesCode(
            Profile::RelocateToEvent,
            Profile::NotifySignature,
            sizeof(Profile::NotifySignature)
        ) || !GameMemory::MatchesCode(
            Profile::ConstructResumeEvent,
            Profile::ConstructResumeEventSignature,
            sizeof(Profile::ConstructResumeEventSignature)
        ) || !GameMemory::MatchesCode(
            Profile::AllocateEvent,
            Profile::AllocateEventSignature,
            sizeof(Profile::AllocateEventSignature)
        ) || !GameMemory::MatchesCode(
            Profile::LeaveSafehouse,
            Profile::LeaveSafehouseSignature,
            sizeof(Profile::LeaveSafehouseSignature)
        ))
    {
        return false;
    }

    if (!GameMemory::MatchesCode(
            Profile::BountyEvent,
            Profile::BountyEventSignature,
            sizeof(Profile::BountyEventSignature)
        ) || !GameMemory::MatchesCode(
            Profile::BountyNotify,
            Profile::NotifySignature,
            sizeof(Profile::NotifySignature)
        ))
    {
        return false;
    }
    callbacks = value;
    if (bountyNotifyHook.
        Attach(
            Profile::BountyNotify,
            reinterpret_cast<const void*>(&OnBountyNotify),
            Profile::NotifySignature,
            sizeof(Profile::NotifySignature)
        ) && notifyHook.
        Attach(
            Profile::Notify,
            reinterpret_cast<const void*>(&Notify),
            Profile::NotifySignature,
            sizeof(Profile::NotifySignature)
        ) && gridHook.
        Attach(
            Profile::GridRefresh,
            reinterpret_cast<const void*>(&RefreshGrid),
            Profile::GridRefreshSignature,
            sizeof(Profile::GridRefreshSignature)
        ) && mapHook.
        Attach(
            Profile::MapRefresh,
            reinterpret_cast<const void*>(&RefreshMap),
            Profile::MapRefreshSignature,
            sizeof(Profile::MapRefreshSignature)
        ) && buildHook.
        Attach(
            Profile::Build,
            reinterpret_cast<const void*>(&Build),
            Profile::BuildSignature,
            sizeof(Profile::BuildSignature)
        ) && overviewHook.Attach(
            Profile::Overview,
            reinterpret_cast<const void*>(&ShowOverview),
            Profile::OverviewSignature,
            sizeof(Profile::OverviewSignature)
        ) && milestoneHudHook.Attach(
            Profile::MilestoneHudTick,
            reinterpret_cast<const void*>(&OnMilestoneHudTick),
            Profile::MilestoneHudTickSignature,
            sizeof(Profile::MilestoneHudTickSignature)
        ))
    {
        installed = true;
        return true;
    }
    milestoneHudHook.Restore();
    bountyNotifyHook.Restore();
    overviewHook.Restore();
    buildHook.Restore();
    mapHook.Restore();
    gridHook.Restore();
    notifyHook.Restore();
    return false;
}
} // namespace cpa::nfs
