#include <windows.h>
#include <NFSMODSDK/Game.MW05/Audio/NativeAudioObjects.h>

#include <cstdlib>
#include <cstdio>

#include "audio/music/police_pursuit_music.hpp"
#include "audio/police_siren.hpp"
#include "audio/siren_math.hpp"
#include "career/police_campaign.hpp"
#include "career/police_fleet.hpp"
#include "career/police_career.hpp"
#include "platform/sdk.hpp"
#include "game/settings.hpp"
#include <NFSMODSDK/Game.MW05/Pursuit/CopManager.h>
#include <NFSMODSDK/Game.MW05/Race/GRaceStatus.h>
#include <NFSMODSDK/Game.MW05/Audio/NativeSpeech.h>
#include <NFSMODSDK/Game.MW05/Pursuit/AICopManager.h>
#include <NFSMODSDK/Game.MW05/ExecutableProfile.h>
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <NFSMODSDK/Game.MW05/Hud/HudMinimap.h>
#include <NFSMODSDK/Game.MW05/Hud/HudWidgets.h>
#include "ui/frontend/main_menu_framework.hpp"
#include "career/police_career_profile.hpp"
#include "career/promotion_messages.hpp"
#include "career/frontend/police_career_menu.hpp"
#include <NFSMODSDK/Game.MW05/Pursuit/Pursuit.h>
#include <NFSMODSDK/Game.MW05/Race/RaceStatus.h>
#include <NFSMODSDK/Game.MW05/Vehicle/Vehicle.h>
#include "world/world_system.hpp"
#include "player/player_attachable.hpp"
#include "player/player_pursuit_ai.hpp"
#include "pursuit/pursuit_session.hpp"
#include "pursuit/police_pursuit_continuation.hpp"
#include "pursuit/police_target_selector.hpp"
#include "pursuit/racer_heat_controller.hpp"
#include "race/police_race.hpp"
#include "race/police_race_controller.hpp"
#include "player/police_player_lifecycle.hpp"

namespace {
// Minimal native interface fixture: CVehicle derives Simable through IVehicle.
struct VehicleBindingFixture
{
    void** vtable;
    void* simableStorage[3]{};
};

cpa::native::ISimable* NFSMOD_THISCALL BindingFixtureGetSimable(cpa::native::IVehicle* vehicle)
{
    return reinterpret_cast<cpa::native::ISimable*>(
        reinterpret_cast<VehicleBindingFixture*>(vehicle)->simableStorage);
}


std::uint32_t g_forceStopArgument = 0;
cpa::native::IVehicle* g_forceStopVehicle = nullptr;

void NFSMOD_THISCALL RecordForceStop(
    cpa::native::IVehicle* vehicle, std::uint32_t argument) {
    g_forceStopVehicle = vehicle;
    g_forceStopArgument = argument;
}

void RequireAt(bool condition, int line) {
    if (!condition) {
        std::fprintf(stderr, "CoreTest assertion failed at line %d\n", line);
        std::abort();
    }
}
#define Require(condition) RequireAt((condition), __LINE__)

cpa::nfs::CMainMenuFramework::InputDisposition ActivateTestMainMenuItem(
    void*, const cpa::nfs::CMainMenuFramework::SAction&) {
    return cpa::nfs::CMainMenuFramework::InputDisposition::Consumed;
}

}  // namespace

int main(int argc, char** argv) {
    {
        // A failed second registration must release the first registry slot.
        cpa::nfs::Phone phone;
        cpa::nfs::CGameLanguage language;
        cpa::career::CPoliceCareerProfile profile;
        cpa::career::CPoliceCareerMenu menu;
        cpa::career::CareerPromotionMessages messages;
        int owners[17]{};
        const auto textSource = +[](void*, std::uint32_t, const char*&) { return false; };
        const auto messageSource = +[](void*, unsigned, cpa::nfs::PhoneMessage*&) { return false; };
        for (unsigned i = 0; i < 16; ++i) {
            Require(language.AddTextSource(textSource, &owners[i]));
            if (i < 15) Require(phone.AddMessageSource(messageSource, &owners[i]));
        }
        Require(!messages.Bind(profile, menu, phone, language));
        Require(phone.AddMessageSource(messageSource, &owners[16]));
        phone.RemoveMessageSource(&owners[16]);
        language.RemoveTextSource(&owners[15]);
        Require(messages.Bind(profile, menu, phone, language));
        messages.Unbind();
        Require(language.AddTextSource(textSource, &owners[15]));
        Require(phone.AddMessageSource(messageSource, &owners[16]));
    }
    {
        using Callback = bool (*)(void*, unsigned, unsigned&);
        struct ConcurrentSources {
            cpa::BorrowedSources<Callback> sources;
            unsigned owner = 37;
        } context;
        // Use the explicit Win32 thread convention on the 32-bit target.
        struct Thread {
            static DWORD WINAPI Run(void* p) {
                auto& c = *static_cast<ConcurrentSources*>(p);
                const auto callback = +[](void* owner, unsigned key, unsigned& result) {
                    result = *static_cast<unsigned*>(owner) + key; return true;
                };
                for (unsigned i = 0; i < 10000; ++i) {
                    Require(c.sources.Add(callback, &c.owner));
                    c.sources.Remove(&c.owner);
                }
                return 0;
            }
        };
        HANDLE thread = CreateThread(nullptr, 0, &Thread::Run, &context, 0, nullptr);
        Require(thread != nullptr);
        for (unsigned i = 0; i < 10000; ++i) {
            unsigned result = 0;
            if (context.sources.Resolve(i, result)) Require(result == 37 + i);
        }
        Require(WaitForSingleObject(thread, 10000) == WAIT_OBJECT_0);
        CloseHandle(thread);
    }
    {
    cpa::CPoliceSiren policeSiren{};
    alignas(4) std::uint8_t containerStorage[mw05::CARSFX_Container::MinimumReadableSize]{};
    alignas(4) std::uint8_t stateStorage[mw05::VehicleAudioState::MinimumReadableSize]{};
    auto* audioContainer = reinterpret_cast<mw05::CARSFX_Container*>(containerStorage);
    auto* audioState = reinterpret_cast<mw05::VehicleAudioState*>(stateStorage);
    mw05::GetField<mw05::VehicleAudioState*>(containerStorage, offsetof(mw05::native::CARSFX_Container, mState)) = audioState;
    policeSiren.RecordContainer(audioContainer);
    Require(policeSiren.FindContainer(audioState) == audioContainer);
    policeSiren.GetState().m_pPlayerSimable =
        reinterpret_cast<cpa::native::ISimable*>(0x451);
    policeSiren.GetState().m_nLiveState = 1;
    policeSiren.ResetController();
    Require(
        policeSiren.GetState().m_pPlayerSimable ==
        nullptr);
    Require(
        policeSiren.GetState().m_nLiveState == -1);

    Require(policeSiren.FindContainer(audioState) == audioContainer);
    policeSiren.Reset();
    Require(policeSiren.FindContainer(audioState) == nullptr);

    }
    if (argc == 2 && lstrcmpA(argv[1], "--refactor") == 0) return 0;
    {
        using cpa::career::CPoliceCareerProfile;
        Require(CPoliceCareerProfile::IsNativeProfilePath(
            "C:\\users\\dan\\Documents\\NFS Most Wanted\\POLICE\\POLICE"));
        Require(CPoliceCareerProfile::IsNativeProfilePath(
            "Z:/home/dan/NFS Most Wanted/SERVICE/SERVICE"));
        Require(!CPoliceCareerProfile::IsNativeProfilePath(
            "C:\\users\\dan\\Documents\\NFS Most Wanted\\POLICE\\Presets\\00.bin"));
        Require(!CPoliceCareerProfile::IsNativeProfilePath(
            "C:\\users\\dan\\Documents\\NFS Most Wanted\\RACER\\OTHER"));
        char sidecar[MAX_PATH]{};
        Require(CPoliceCareerProfile::BuildSidecarPath(
            "C:\\NFS Most Wanted\\POLICE\\POLICE",
            sidecar, sizeof(sidecar)));
        Require(lstrcmpA(
            sidecar,
            "C:\\NFS Most Wanted\\POLICE\\POLICE.CopPlayerAllyPolice") == 0);
        char tooSmall[8]{};
        Require(!CPoliceCareerProfile::BuildSidecarPath(
            "C:\\NFS Most Wanted\\POLICE\\POLICE",
            tooSmall, sizeof(tooSmall)));
    }
    {
        cpa::nfs::CMainMenuFramework framework{};
        cpa::nfs::CMainMenuFramework::SItemDescriptor item{};
        item.szId = "test_item";
        item.nIconHash = 0x12345678u;
        item.nLanguageHash = 0x87654321u;
        item.pActivate = &ActivateTestMainMenuItem;
        cpa::nfs::CMainMenuFramework::TItemHandle handle =
            cpa::nfs::CMainMenuFramework::InvalidItem;
        Require(framework.RegisterItem(item, &handle));
        Require(handle == 0u);
        Require(framework.GetItemCount() == 1u);
        Require(!framework.RegisterItem(item));
        item.szId = "invalid_item";
        item.nIconHash = 0u;
        Require(!framework.RegisterItem(item));
    }
    Require(
        mw05::address::function::FEPackageStartup ==
        0x005BC4D0u);
    Require(
        mw05::address::function::CreateDirectGenericDialog ==
        0x00598BB0u);
    Require(
        mw05::address::function::CreateNewPresetCar ==
        0x00590A20u);
    Require(
        mw05::address::function::CreateNewCareerCar ==
        0x00599D20u);
    Require(
        mw05::address::global::FrontendDatabase ==
        0x0091CF90u);
    Require(
        mw05::address::global::Kernel32CreateFileAIat ==
        0x008902ACu);
    Require(
        mw05::address::global::Kernel32CloseHandleIat ==
        0x00890078u);
    Require(
        mw05::layout::UserProfileCurrentBin == 0xB0u);
    Require(
        mw05::layout::UserProfilePlayerCarDatabase ==
        0x414u);
    Require(
        mw05::layout::FEPlayerCarDatabaseSize ==
        0x8CC8u);
    Require(
        !cpa::PoliceFleetProgression::IsValidCareerBin(0));
    Require(
        !cpa::PoliceFleetProgression::IsValidCareerBin(17));
    Require(
        cpa::PoliceFleetProgression::GetUnlockedVehicleCount(16) == 1);
    Require(cpa::PoliceFleetProgression::GetUnlockedVehicleCount(13) == 1);
    Require(cpa::PoliceFleetProgression::GetUnlockedVehicleCount(12) == 2);
    Require(cpa::PoliceFleetProgression::GetUnlockedVehicleCount(8) == 4);
    Require(cpa::PoliceFleetProgression::GetUnlockedVehicleCount(4) == 4);
    Require(cpa::PoliceFleetProgression::GetUnlockedVehicleCount(1) == 4);
    Require(
        cpa::PoliceFleetProgression::GetUnlockedVehicleMask(16) == 0x01u);
    Require(cpa::PoliceFleetProgression::GetUnlockedVehicleMask(12) == 0x003u);
    Require(cpa::PoliceFleetProgression::GetUnlockedVehicleMask(8) == 0x08Bu);
    Require(cpa::PoliceFleetProgression::GetUnlockedVehicleMask(4) == 0x08Bu);
    Require(
        cpa::PoliceFleetProgression::GetNewlyUnlockedVehicleMask(13, 12) ==
        0x02u);
    Require(cpa::PoliceFleetProgression::GetNewlyUnlockedVehicleMask(9, 8) == 0u);
    Require(cpa::PoliceFleetProgression::GetNewlyUnlockedVehicleMask(5, 4) == 0u);
    Require(cpa::PoliceFleetProgression::GetNewlyUnlockedVehicleMask(12, 11) == 0x080u);
    Require(
        cpa::PoliceCareerProgression::GetClosedCaseCount(16) == 0);
    Require(
        cpa::PoliceCareerProgression::GetClosedCaseCount(12) == 4);
    Require(
        cpa::PoliceCareerProgression::GetClosedCaseCount(1) == 15);
    Require(
        cpa::PoliceCareerProgression::GetRankForBin(0) == nullptr);
    Require(
        cpa::PoliceCareerProgression::GetRankForBin(17) == nullptr);
    Require(cpa::PoliceCareerProgression::GetRankForBin(16)->rank == 1u);
    Require(cpa::PoliceCareerProgression::GetRankForBin(12)->rank == 5u);
    Require(cpa::PoliceCareerProgression::GetRankForBin(8)->rank == 9u);
    Require(cpa::PoliceCareerProgression::GetRankForBin(4)->rank == 10u);
    Require(cpa::PoliceCareerProgression::GetRankForBin(1)->rank == 10u);
    {
        using cpa::PoliceCampaignDirector;
        cpa::PoliceCampaignState state{};
        Require(PoliceCampaignDirector::GetCases().size() == 15u);
        Require(PoliceCampaignDirector::GetActiveCase(state) != nullptr);
        Require(lstrcmpA(
            PoliceCampaignDirector::GetActiveCase(state)->szSuspectId,
            "SONNY") == 0);
        Require(!PoliceCampaignDirector::IsWarrantUnlocked(state));

        const auto failure = PoliceCampaignDirector::RecordRaceResult(
            state, false, 0u, 1u);
        Require(failure.bChanged);
        Require(!failure.bRegularOperationCompleted);
        Require(state.nCompletedOperations == 0u);
        Require(state.nEscapedSuspects == 1u);

        for (std::uint8_t operation = 0u; operation < 3u; ++operation)
        {
            const auto result = PoliceCampaignDirector::RecordRaceResult(
                state, true, static_cast<std::uint8_t>(operation + 1u), 0u);
            Require(result.bRegularOperationCompleted);
            Require(result.nOperationIndex == operation);
            Require(!result.bCaseClosed);
        }
        Require(!PoliceCampaignDirector::IsWarrantUnlocked(state));
        Require(!PoliceCampaignDirector::RecordRaceResult(state, true, 1u, 0u, 15u).bCaseClosed);
        // No assignment means no progress; each pursuit credits only its snapshot.
        Require(PoliceCampaignDirector::RecordMilestoneArrest(state, {}) == 0u);
        Require(PoliceCampaignDirector::RecordMilestoneArrest(state, {60.0f, 5.0f, 0, 0u}) == 0x01u);
        Require(!PoliceCampaignDirector::IsWarrantUnlocked(state));
        Require(PoliceCampaignDirector::RecordMilestoneArrest(state, {90.0f, 5.0f, 0, 1u}) == 0u);
        Require(PoliceCampaignDirector::RecordMilestoneArrest(state, {89.0f, 5.0f, 0, 1u}) == 0u);
        Require(PoliceCampaignDirector::RecordMilestoneArrest(state, {120.0f, 5.0f, 0, 1u}) == 0x02u);
        Require(!PoliceCampaignDirector::IsWarrantUnlocked(state));
        Require(PoliceCampaignDirector::RecordMilestoneArrest(state, {60.0f, 3.0f, 0, 2u}) == 0x04u);
        Require(!PoliceCampaignDirector::IsWarrantUnlocked(state));
        state.nCaseExperience[0] = PoliceCampaignDirector::GetRequiredCaseExperience(state.nCurrentBin);
        Require(PoliceCampaignDirector::IsWarrantUnlocked(state));
        Require(state.nMilestoneArrests[0] == 0u);
        Require(PoliceCampaignDirector::RecordMilestoneArrest(state, {60.0f, 3.0f, 0, 3u}) == 0u);
        Require(PoliceCampaignDirector::RecordMilestoneArrest(state, {60.0f, 3.0f, 0, 3u}) == 0u);
        Require(PoliceCampaignDirector::RecordMilestoneArrest(state, {60.0f, 3.0f, 0, 3u}) == 0x08u);
        Require(state.nMilestoneArrests[0] == 3u);
        Require(PoliceCampaignDirector::RecordMilestoneArrest(state, {-1.0f, 3.0f, 0, 4u}) == 0u);
        Require(PoliceCampaignDirector::RecordMilestoneArrest(state, {119.0f, 3.0f, 0, 4u}) == 0u);
        Require(PoliceCampaignDirector::RecordMilestoneArrest(state, {120.0f, 3.0f, -1, 4u}) == 0u);
        Require(PoliceCampaignDirector::RecordMilestoneArrest(state, {120.0f, 3.0f, 0, 4u}) == 0x10u);
        Require(PoliceCampaignDirector::RecordMilestoneArrest(state, {120.0f, 3.0f, 0, 4u}) == 0u);
        Require(state.nServicePoints == 0u);

        // Only this case's arrested boss can execute the warrant. Ordinary
        // wins, a different boss and a failed attempt retain preparation.
        const auto preparedMask = state.nCompletedOperationMasks[0];
        Require(!PoliceCampaignDirector::RecordRaceResult(state, true, 1u, 0u).bCaseClosed);
        Require(!PoliceCampaignDirector::RecordRaceResult(state, true, 1u, 0u, 14u).bCaseClosed);
        Require(!PoliceCampaignDirector::RecordRaceResult(state, false, 0u, 1u, 15u).bCaseClosed);
        Require(state.nCompletedOperationMasks[0] == preparedMask);
        Require(state.nCurrentBin == 16u);

        Require(!PoliceCampaignDirector::RecordRaceResult(state, true, 1u, 0u, 15u).bCaseClosed);
        Require(state.nMilestoneMasks[0] == 0x1Fu);
        Require(state.nCaseExperience[0] == PoliceCampaignDirector::GetRequiredCaseExperience(16u));
        const auto warrant = PoliceCampaignDirector::RecordRaceResult(state, true, 1u, 0u, 15u, true);
        Require(warrant.bWarrantCompleted);
        Require(warrant.bCaseClosed);
        Require(!warrant.bCampaignCompleted);
        Require(state.nCurrentBin == 15u);
        Require(state.nClosedCases == 1u);
        Require(state.nCompletedOperations == 4u);
        Require(!PoliceCampaignDirector::RecordRaceResult(state, true, 1u, 0u, 15u).bCaseClosed);
        Require(state.nCurrentBin == 15u);
        Require(state.nCompletedOperationMasks[1] == 0u);
        Require(state.nMilestoneMasks[1] == 0u);
        Require(!PoliceCampaignDirector::IsWarrantUnlocked(state));
        Require(state.nServicePoints == 0u);
        Require(lstrcmpA(
            PoliceCampaignDirector::GetActiveCase(state)->szSuspectId,
            "TAZ") == 0);
    }
    {
        cpa::PoliceCampaignState migrated{};
        migrated.nCurrentBin = 12u;
        cpa::PoliceCampaignDirector::Normalize(migrated);
        Require(migrated.nClosedCases == 4u);
        Require((migrated.nCompletedWarrantMask & 0x000Fu) == 0x000Fu);
        Require(migrated.nCompletedOperationMasks[0] == 0x07u);
        Require(migrated.nCompletedOperationMasks[4] == 0u);
        Require(migrated.nCompletedOperations == 16u);

        migrated.nCompletedOperations = 18u;
        cpa::PoliceCampaignDirector::Normalize(migrated);
        Require(migrated.nCompletedOperationMasks[4] == 0x03u);
        Require(migrated.nCompletedOperations == 18u);
    }
    {
        cpa::PoliceCampaignState campaign{};
        while (campaign.nCurrentBin > cpa::PoliceCampaignCompletedBin)
        {
            const auto* active =
                cpa::PoliceCampaignDirector::GetActiveCase(campaign);
            Require(active != nullptr);
            for (std::uint8_t operation = 0u;
                 operation < active->nRequiredOperations;
                 ++operation)
            {
                const auto result =
                    cpa::PoliceCampaignDirector::RecordRaceResult(
                        campaign, true, 1u, 0u);
                Require(result.bRegularOperationCompleted);
            }
            for (std::uint8_t assignment = 0u; assignment < 3u; ++assignment)
                cpa::PoliceCampaignDirector::RecordMilestoneArrest(campaign, {30.0f, 5.0f, 0, assignment});
            const auto warrant = cpa::PoliceCampaignDirector::RecordRaceResult(
            campaign, true, 1u, 0u, static_cast<std::uint8_t>(campaign.nCurrentBin - 1u), true
            );
            Require(warrant.bWarrantCompleted);
        }
        Require(campaign.nCurrentBin == 1u);
        Require(campaign.nClosedCases == 15u);
        Require(campaign.nCampaignCompleted == 1u);
        Require(campaign.nCompletedOperations == 78u);
        Require(cpa::PoliceCampaignDirector::GetActiveCase(campaign) == nullptr);
    }
    {
        using cpa::PoliceCareerProgression;
        Require(PoliceCareerProgression::GetArrestExperience(1.0f) == 1000u);
        Require(PoliceCareerProgression::GetArrestExperience(5.9f) == 5000u);
        Require(PoliceCareerProgression::GetArrestExperience(0.0f) == 0u);
        Require(PoliceCareerProgression::AddExperience(0xFFFFFFFEu, 5000u) == 0xFFFFFFFFu);
        for (const auto& rank : PoliceCareerProgression::GetRanks()) {
            Require(PoliceCareerProgression::GetRankForExperience(rank.experienceRequired).rank == rank.rank);
            if (rank.experienceRequired != 0u) {
                Require(PoliceCareerProgression::GetRankForExperience(rank.experienceRequired - 1u).rank != rank.rank);
                Require(PoliceCareerProgression::GetExperienceToNextRank(rank.experienceRequired - 1u) == 1u);
            }
        }
        cpa::career::CPoliceCareerProfile::SState state{};
        for (unsigned i = 0u; i < 25u; ++i)
            state.nExperience = PoliceCareerProgression::AddExperience(
                state.nExperience, PoliceCareerProgression::GetArrestExperience(1.0f));
        Require(state.GetServiceBin() == 15u);
        Require(state.nClosedCases == 0u && state.nCurrentBin == 16u);
        Require(PoliceCareerProgression::GetExperienceToNextRank(state.nExperience) == 15000u);
        state.nExperience = 810000u;
        Require(state.GetServiceBin() == 7u);
        Require(PoliceCareerProgression::GetExperienceToNextRank(state.nExperience) == 0u);
        // A completed story alone cannot promote a new XP career.
        state.nExperience = 0u;
        state.nCurrentBin = 1u;
        cpa::PoliceCampaignDirector::Normalize(state);
        Require(state.GetServiceBin() == 16u);
    }
    const auto& fleet =
        cpa::PoliceFleetProgression::GetVehicles();
    Require(lstrcmpiA(fleet[0].modelName, "cs_viper_copmidsize") == 0);
    Require(lstrcmpiA(fleet[1].modelName, "cs_gto_copgto") == 0);
    Require(lstrcmpiA(fleet[2].modelName, "") == 0);
    Require(lstrcmpiA(fleet[3].modelName, "cs_c6_copsporthench") == 0);
    Require(
        mw05::address::function::FEngSetFormattedText ==
        0x005253B0u);
    Require(
        mw05::address::function::FEngSetNamedFormattedText ==
        0x005252D0u);
    Require(
        mw05::address::function::FEngShowObject ==
        0x00514CC0u);
    Require(
        mw05::address::function::FEngHideObject ==
        0x00514C70u);
    Require(
        mw05::address::function::CarSelectRefresh ==
        0x007ADA50u);
    Require(
        mw05::address::function::CarSelectNotify ==
        0x007C1770u);
    Require(
        sizeof(
            mw05::profile::
                kExpectedCarSelectRefreshPrologue) ==
        8u);
    Require(
        sizeof(
            mw05::profile::
                kExpectedCarSelectNotifyPrologue) ==
        6u);
    Require(
        mw05::address::function::FEngSetLanguageHash ==
        0x00525220u);
    Require(
        mw05::feng_message::PadButton0 ==
        0xC519BFBFu);
    Require(
        mw05::address::function::FEngSetObjectCenter ==
        0x00525050u);
    Require(
        mw05::address::function::FEngLoadPackage ==
        0x00516990u);
    Require(
        mw05::address::callsite::HudPackageLoad ==
        0x005A6754u);
    Require(
        mw05::address::function::FEngIsPackageLoaded ==
        0x00516B50u);
    Require(
        mw05::address::function::FEngFindPackage ==
        0x00516AF0u);
    Require(
        mw05::address::function::FEngFindTextObject ==
        0x005251E0u);
    Require(
        mw05::address::function::FEngHashString ==
        0x00460BF0u);
    Require(
        mw05::address::function::FEngFindObject ==
        0x00524850u);
    Require(
        mw05::address::function::FEngQueuePackageMessage ==
        0x00516C90u);
    Require(
        mw05::address::function::FEngSwitchScreen ==
        0x00525940u);
    Require(
        mw05::address::function::RegisterFEngScreenFactory ==
        0x00571F30u);
    Require(
        mw05::address::function::UIMainBuildOptions ==
        0x00544E50u);
    Require(
        mw05::address::callsite::UIMainBuildOptions ==
        0x0054FD11u);
    Require(
        mw05::address::callsite::UIMainFinalizeOptions ==
        0x005451F3u);
    Require(
        mw05::address::function::UIMainNotify ==
        0x00559FC0u);
    Require(
        mw05::address::function::IconScrollerRefresh ==
        0x00573870u);
    Require(
        mw05::address::function::GameAllocate ==
        0x00652AD0u);
    Require(
        mw05::address::function::DestroyMainMenuIconOption ==
        0x00528AA0u);
    Require(
        mw05::address::function::FEPackageFindObjectByHash ==
        0x005B8550u);
    Require(
        mw05::address::function::FEPackageConnectObjectResources ==
        0x005B87E0u);
    Require(
        mw05::address::function::FEPackageBuildMouseObjectStateList ==
        0x005B88F0u);
    Require(
        mw05::address::global::FEngManager ==
        0x0091CADCu);
    Require(
        mw05::address::global::FEngScreenFactoryTableBegin ==
        0x008F4320u);
    Require(
        mw05::address::function::UIMainCareerOptionReact ==
        0x0051AC80u);
    Require(
        mw05::address::function::CareerContinueOptionReact ==
        0x0051FF10u);
    Require(
        mw05::address::function::CareerNewOptionReact ==
        0x00532150u);
    Require(
        mw05::address::function::CareerCarSelectOptionReact ==
        0x00532080u);
    Require(
        mw05::address::callsite::CareerNewAddOption ==
        0x005322C6u);
    Require(
        mw05::address::global::FEngScreenFactoryTableEnd ==
        0x008F48B0u);
    Require(
        (mw05::address::global::FEngScreenFactoryTableEnd -
         mw05::address::global::FEngScreenFactoryTableBegin) /
            8u ==
        178u);
    Require(
        mw05::address::vtable::UIMain ==
        0x0089EAD4u);
    Require(
        mw05::feng_message::ButtonPressed ==
        0x0C407210u);
    Require(
        mw05::frontend_mode::StockMask ==
        0x1FFu);
    Require(
        mw05::layout::GenericMessageSecondLine ==
        0x40u);
    Require(mw05::layout::FEObjectType == 0x18u);
    Require(mw05::layout::FEObjectNameHash == 0x10u);
    Require(mw05::layout::FEObjectSize == 0x5Cu);
    Require(mw05::layout::FEPackageObjectList == 0x44u);
    Require(mw05::layout::FEPackageObjectCount == 0x48u);
    Require(mw05::layout::FEPackageObjectHead == 0x4Cu);
    Require(mw05::layout::FEPackageObjectTail == 0x50u);
    Require(mw05::layout::FEGroupChildCount == 0x60u);
    Require(mw05::layout::FEGroupFirstChild == 0x64u);
    Require(
        mw05::layout::FEObjectRenderState == 0x2Cu);
    Require(
        mw05::layout::FERenderStateCenterX == 0x1Cu);
    Require(
        mw05::layout::FERenderStateCenterY == 0x20u);
    Require(
        mw05::layout::FERenderStateScaleX == 0x38u);
    Require(
        mw05::layout::FERenderStateScaleY == 0x3Cu);
    Require(mw05::layout::IconOptionSize == 0x4Cu);
    Require(mw05::layout::UIMainSize == 0x14Cu);
    Require(
        mw05::layout::IconScrollerCurrentOption ==
        0x38u);
    Require(
        mw05::layout::IconScrollerNextOptionIndex ==
        0x50u);
    Require(
        mw05::layout::IconScrollerRightBoundaryOption ==
        0x5Cu);
    Require(
        mw05::layout::IconScrollerPrimaryText ==
        0x12Cu);
    Require(
        mw05::layout::FrontendDatabaseMainMenuMode ==
        0x12Cu);
    {
        alignas(void*) std::uint8_t textStorage[0x40]{};
        alignas(float) std::uint8_t renderStorage[0x40]{};
        mw05::GetField<int>(
            textStorage,
            mw05::layout::FEObjectType) =
            mw05::layout::FEObjectTypeText;
        mw05::GetField<void*>(
            textStorage,
            mw05::layout::FEObjectRenderState) =
            renderStorage;
        mw05::GetField<float>(
            renderStorage,
            mw05::layout::FERenderStateCenterX) =
            123.0f;
        mw05::GetField<float>(
            renderStorage,
            mw05::layout::FERenderStateCenterY) =
            45.0f;

        cpa::nfs::CFEText text(textStorage);
        float x = 0.0f;
        float y = 0.0f;
        Require(text.IsValid());
        Require(text.IsVisible());
        Require(text.GetCenter(x, y));
        Require(x == 123.0f);
        Require(y == 45.0f);
        mw05::GetField<std::uint32_t>(
            textStorage,
            mw05::layout::FEObjectFlags) =
            mw05::layout::FEObjectHidden;
        Require(!text.IsVisible());
    }
    Require(offsetof(mw05::native::GRaceStatus, mRacerCount) == 0x1958u);
    Require(offsetof(mw05::native::GRaceStatus, mIsLoading) == 0x195Cu);
    Require(offsetof(mw05::native::GRaceStatus, mPlayMode) == 0x1960u);
    Require(offsetof(mw05::native::GRaceStatus, mRaceParameters) == 0x1968u);
    Require(offsetof(mw05::native::GRaceStatus, mRaceTimerRunning) == 0x1978u);
    Require(offsetof(mw05::native::GRaceStatus, mActivelyRacing) == 0x198Au);
    Require(offsetof(mw05::native::GRacerInfo, mBusted) == 0x1Fu);
    Require(
        offsetof(mw05::native::GRacerInfo, mChallengeComplete) == 0x20u);
    Require(offsetof(mw05::native::GRacerInfo, mFinished) == 0x21u);
    Require(
        offsetof(mw05::native::GRacerInfo, mDidNotFinish) == 0x190u);
    Require(
        mw05::address::function::GetRaceType ==
        0x005FAA20u);
    Require(
        mw05::address::function::NotifyRaceFinished ==
        0x006119F0u);
    Require(
        mw05::address::function::ShowRaceOverMessage ==
        0x006120C0u);
    Require(
        mw05::address::function::AllocateEvent ==
        0x00627400u);
    Require(
        mw05::address::function::
            ConstructShowResultsEvent ==
        0x00642140u);
    Require(
        mw05::address::function::
            RaceStatusSetActivelyRacing ==
        0x00604050u);
    Require(
        mw05::address::function::
            SetPerpetratorHeat ==
        0x00409060u);
    Require(
        mw05::address::function::
            GetRaceMaximumHeatLevel ==
        0x005FC2C0u);
    Require(
        mw05::slot::PerpetratorGetHeat == 1u);
    Require(
        mw05::slot::PerpetratorSetHeat == 2u);
    Require(
        mw05::slot::PerpetratorLevelProfile == 4u);
    Require(
        mw05::slot::PerpetratorSupportProfile == 5u);
    Require(
        mw05::address::function::MusicFlowSetControl ==
        0x004DFB80u);
    Require(
        mw05::address::function::CopSpawnServiceEnqueue ==
        0x00439DD0u);
    Require(
        mw05::address::function::CopSpawnServiceReset ==
        0x00411410u);
    Require(
        mw05::layout::PursuitIsPerpBusted == 0xE8u);
    Require(
        mw05::layout::PursuitPerpInSight == 0x114u);
    Require(
        mw05::layout::PursuitState == 0x218u);
    Require(
        mw05::layout::PursuitStateTimer == 0x21Cu);
    Require(
        mw05::layout::PursuitTimeSinceAnyCopSawPerp ==
        0x128u);
    Require(
        mw05::layout::PursuitLastKnownLocation ==
        0x118u);
    Require(
        mw05::layout::PursuitObjectSize == 0x28Cu);
    Require(
        offsetof(mw05::native::AICopManager, mActivePoliceCount) == 0x94u);
    Require(
        offsetof(mw05::native::AICopManager, mMaximumPoliceCount) == 0x98u);
    Require(
        offsetof(mw05::native::AICopManager, mSupportRequestCount) == 0xB8u);
    Require(
        offsetof(mw05::native::AICopManager, mSupportRequestPursuit) == 0xBCu);
    Require(
        mw05::address::function::GetPursuitSupportRequest ==
        0x004194B0u);
    Require(mw05::slot::PursuitSupportRequest == 33u);
    Require(mw05::slot::PursuitStatus == 69u);
    Require(mw05::slot::PursuitHudUnitCount == 52u);
    Require(
        mw05::slot::PursuitElapsedSeconds == 6u);
    Require(
        mw05::slot::PursuitBoardBackupSeconds == 5u);
    Require(mw05::slot::PursuitBoardTargetInSight == 6u);
    Require(mw05::slot::PursuitBoardElapsedSeconds == 7u);
    Require(mw05::slot::PursuitBoardTakedownCount == 11u);
    Require(mw05::slot::PursuitBoardBounty == 15u);
    Require(
        mw05::slot::PursuitCooldownSecondsRemaining == 8u);
    Require(mw05::slot::PursuitEvadeLevel == 7u);
    Require(mw05::slot::PursuitMethodCount == 81u);
    Require(mw05::slot::PursuitArrestProgress == 24u);
    Require(
        mw05::layout::PursuitCooldownSecondsRemaining == 0x100u);
    Require(mw05::layout::PursuitEvadeLevel == 0xFCu);
    Require(
        mw05::layout::PursuitElapsedSeconds == 0xB4u);
    Require(
        cpa::nfs::CHudMinimap::ResolvePolicePlayerColor(
            cpa::nfs::ePPMS_Patrol, 0u) ==
        0xFFCCCCCCu);
    Require(
        cpa::nfs::CHudMinimap::ResolvePolicePlayerColor(
            cpa::nfs::ePPMS_Pursuit, 1u) ==
        0xFF0000FFu);
    Require(
        cpa::nfs::CHudMinimap::ResolvePolicePlayerColor(
            cpa::nfs::ePPMS_Pursuit, 5u) ==
        0xFFA00000u);
    Require(
        cpa::nfs::CHudMinimap::ResolvePolicePlayerColor(
            cpa::nfs::ePPMS_Pursuit, 3u) ==
        0xFFCCCCCCu);
    Require(
        mw05::address::function::GetVehicleInterfaceHandle ==
        0x004040E0u);
    Require(mw05::slot::VehicleForceStopOn == 27u);
    Require(mw05::vehicle_stop::ForceStop == 1u);
    Require(mw05::vehicle_stop::InstantStop == 2u);
    Require(mw05::vehicle_stop::ArrestedFreeRoam == 3u);
    Require(
        mw05::address::callsite::CopManagerAddVehicle ==
        0x0043EE8Fu);
    Require(
        mw05::address::function::SoundAiAddNewCop ==
        0x0071FA90u);
    Require(
        mw05::address::function::SoundAiRemoveCop ==
        0x007159D0u);
    Require(
        mw05::address::function::SoundAiSyncPursuit ==
        0x00704E70u);
    Require(
        mw05::address::function::
            SoundAiUpdatePoliceVehicles ==
        0x00720DC0u);
    Require(
        mw05::address::function::
            SoundAiMessageAiPerpBusted ==
        0x0070AD10u);
    Require(
        mw05::address::function::
            EaxCopSetupBullhorn ==
        0x00718DF0u);
    Require(
        mw05::address::function::
            EaxCopAttemptVehicleStop ==
        0x00717DC0u);
    Require(
        mw05::address::function::
            EaxCopReportSuspectUTurn ==
        0x00718FF0u);
    Require(
        mw05::address::function::
            EaxCopReportSuspectBehaviour ==
        0x00718EE0u);
    Require(
        mw05::address::function::
            EaxCopReportSuspectBrake ==
        0x00719420u);
    Require(
        mw05::address::function::
            EaxCopReportCollisionCivilian ==
        0x00719360u);
    Require(
        mw05::address::function::EaxCopLostVisual ==
        0x00718BE0u);
    Require(
        mw05::address::function::EaxCopRegainVisual ==
        0x00718C50u);
    Require(
        mw05::address::function::SoundAiMakeLeader ==
        0x00713310u);
    Require(
        mw05::address::function::
            SoundAiSetupFlowUpdate ==
        0x0071E3F0u);
    Require(
        mw05::address::function::
            SoundAiRoadblockFlowUpdate ==
        0x00720090u);
    Require(
        mw05::address::function::
            SetPursuitBoardBackupSeconds ==
        0x00568CC0u);
    Require(
        mw05::address::callsite::SoundAiSyncPursuit ==
        0x00720887u);
    Require(
        offsetof(mw05::native::SoundAI, mActivityInterface) == 0x2Cu);
    Require(sizeof(mw05::native::SoundAI) == 0x258u);
    Require(
        offsetof(mw05::native::SoundAI, mActorMapBegin) == 0x5Cu);
    Require(
        offsetof(mw05::native::SoundAI, mLatestCop) == 0x100u);
    Require(
        offsetof(mw05::native::SoundAI, mDispatch) == 0xD8u);
    Require(
        offsetof(mw05::native::SoundAI, mLeader) == 0xDCu);
    Require(
        offsetof(mw05::native::SoundAI, mPerpSpeedMph) == 0x108u);
    Require(
        offsetof(mw05::native::SoundAI, mPursuit) == 0x130u);
    Require(
        offsetof(mw05::native::SoundAI, mAiPursuit) == 0x134u);
    Require(
        offsetof(mw05::native::SoundAI, mFocus) == 0x138u);
    Require(
        offsetof(mw05::native::SoundAI, mNearestCopDistance) == 0x13Cu);
    Require(
        offsetof(mw05::native::SoundAI, mCopObservationCount) == 0x148u);
    Require(
        offsetof(mw05::native::SoundAI, mPursuitState) == 0x1D4u);
    Require(
        offsetof(mw05::native::SoundAI, mFlags) == 0x54u);
    Require(
        mw05::layout::SoundAiFlagBusted == 0x80u);
    Require(mw05::layout::SoundAiFocusPursuit == 1);
    Require(mw05::layout::SoundAiFocusStrategy == 2);
    Require(mw05::layout::SoundAiFocusAnytime == 5);
    Require(mw05::layout::SoundAiFocusLost == 666);
    Require(mw05::layout::SoundAiFocusTerminal == 999);
    Require(offsetof(mw05::native::EAXCop, mVoiceId) == 0x0Cu);
    Require(sizeof(mw05::native::EAXCop) == 0x74u);
    Require(
        offsetof(mw05::native::SoundAI, mStrategyFlow) == 0x200u);
    Require(
        offsetof(mw05::native::SoundAI, mRoadblockFlow) == 0x208u);
    Require(mw05::slot::RoadblockFlowUpdate == 10u);
    Require(
        mw05::layout::RoadblockFlowFlags == 0x24u);
    Require(
        mw05::layout::StrategyFlowStage == 0x0Cu);
    Require(
        mw05::layout::AudioManagerMusicContext == 0x24u);
    Require(
        mw05::layout::
            AudioManagerPursuitScoreReferences ==
        0x28u);
    Require(mw05::layout::MusicFlowControl == 0x138u);
    Require(
        mw05::layout::MusicFlowPreviousControl == 0x139u);
    Require(
        mw05::address::vtable::EaxDispatch ==
        0x008B1E18u);
    Require(
        mw05::address::vtable::StrategyFlow ==
        0x008B1EE0u);
    Require(
        mw05::address::vtable::RoadblockFlow ==
        0x008B259Cu);
    Require(
        mw05::address::global::SoundAi == 0x00993CC8u);
    Require(
        mw05::address::global::CopSpawnService ==
        0x0092C67Cu);
    Require(
        mw05::address::vtable::CopSpawnService ==
        0x00891900u);
    Require(
        mw05::address::vtable::EaxCop == 0x008B1FA0u);
    Require(
        mw05::slot::EaxCopMethodCount == 130u);
    Require(
        mw05::slot::SoundAiMethodCount == 22u);
    Require(
        mw05::slot::EaxCopSetupBullhorn == 75u);
    Require(
        mw05::slot::EaxCopAttemptVehicleStop == 32u);
    Require(
        mw05::slot::EaxCopReportSuspectUTurn == 51u);
    Require(
        mw05::slot::EaxCopReportSuspectBehaviour == 49u);
    Require(
        mw05::slot::EaxCopReportSuspectBrake == 101u);
    Require(
        mw05::slot::EaxCopReportCollisionCivilian == 129u);
    Require(mw05::slot::EaxCopLostVisual == 53u);
    Require(mw05::slot::EaxCopRegainVisual == 54u);
    Require(mw05::slot::CopSpawnServiceEnqueue == 7u);
    Require(mw05::slot::CopSpawnServiceReset == 11u);
    Require(
        mw05::layout::HudPursuitBoardArrestProgress == 0x40u);
    Require(
        mw05::layout::HudPursuitBoardBackupSeconds == 0x44u);
    Require(
        mw05::layout::HudPursuitBoardElapsedSeconds == 0x4Cu);
    Require(
        mw05::layout::HudPursuitBoardUnitCount == 0x58u);
    Require(
        mw05::layout::RacerBustStateProgress == 0x3Cu);

    cpa::nfs::GRaceStatus emptyRaceStatus{};
    Require(!emptyRaceStatus.IsValid());
    Require(!emptyRaceStatus.IsRaceTimerRunning());
    Require(emptyRaceStatus.GetRacerCount() == 0);
    Require(!emptyRaceStatus.GetRacer(0).IsValid());
    Require(
        emptyRaceStatus.GetMaximumHeatLevel() ==
        0.0f);

    alignas(void*) std::uint8_t raceStatusStorage[
        offsetof(mw05::native::GRaceStatus, mActivelyRacing) + 1]{};
    cpa::nfs::GRaceStatus raceStatus(
        reinterpret_cast<cpa::native::GRaceStatus*>(raceStatusStorage));
    mw05::GetField<int>(
        raceStatusStorage,
        offsetof(mw05::native::GRaceStatus, mPlayMode)) =
        cpa::nfs::eRPM_Racing;
    mw05::GetField<std::uint8_t>(
        raceStatusStorage,
        offsetof(mw05::native::GRaceStatus, mActivelyRacing)) = 1u;
    Require(raceStatus.IsRacing());
    Require(!raceStatus.IsRaceTimerRunning());
    mw05::GetField<std::uint8_t>(
        raceStatusStorage,
        offsetof(mw05::native::GRaceStatus, mRaceTimerRunning)) = 1u;
    Require(raceStatus.IsRaceTimerRunning());

    Require(
        cpa::CRacerHeatController::ClampMinimum(
            3.0f, 5.0f) == 3.0f);
    Require(
        cpa::CRacerHeatController::ClampMinimum(
            8.0f, 5.0f) == 5.0f);
    Require(
        cpa::CRacerHeatController::ClampMinimum(
            0.0f, 5.0f) == 1.0f);

    cpa::nfs::IPursuit emptyPursuit{};
    Require(!emptyPursuit.IsValid());
    Require(emptyPursuit.GetTargetSimable() == nullptr);
    Require(
        emptyPursuit.GetPursuitStatus() ==
        cpa::nfs::PursuitStatus::Unknown);
    cpa::nfs::CAITarget emptyTarget{};
    Require(!emptyTarget.IsValid());
    Require(emptyTarget.GetSimable() == nullptr);

    cpa::native::IVehicle* policeVehicles[2] = {
        reinterpret_cast<cpa::native::IVehicle*>(0x1010),
        reinterpret_cast<cpa::native::IVehicle*>(0x2020)};
    cpa::nfs::CAICopManager::PoliceVehicleRoster policeRoster(
        policeVehicles, 2, 2);
    Require(policeRoster.IsValid());
    Require(policeRoster.GetCount() == 2);
    Require(policeRoster.Contains(policeVehicles[1]));
    Require(!policeRoster.Contains(
        reinterpret_cast<cpa::native::IVehicle*>(0x3030)));
    cpa::nfs::CAICopManager::PoliceVehicleRoster expandedPoliceRoster(
        policeVehicles, 2048, 2);
    Require(expandedPoliceRoster.IsValid());
    Require(expandedPoliceRoster.GetCount() == 2);

    cpa::nfs::CHudWidgetArray emptyHud{};
    Require(!emptyHud.IsValid());
    Require(!emptyHud.GetPursuitBoard().IsValid());

    cpa::nfs::ISimable emptySimable{};
    Require(!emptySimable.IsValid());
    Require(!emptySimable.GetVehicle().IsValid());
    cpa::nfs::IVehicle emptyVehicle{};
    Require(!emptyVehicle.IsValid());
    Require(!emptyVehicle.GetAIVehiclePtr().IsValid());
    {
        void* vehicleVtable[54]{};
        vehicleVtable[mw05::slot::VehicleForceStopOn] =
            reinterpret_cast<void*>(&RecordForceStop);
        void* vehicleStorage[2]{vehicleVtable, nullptr};
        cpa::nfs::IVehicle vehicle(reinterpret_cast<cpa::native::IVehicle*>(vehicleStorage));
        g_forceStopVehicle = nullptr;
        g_forceStopArgument = 0;
        Require(vehicle.ForceStopOn());
        Require(g_forceStopVehicle == vehicle.GetNativeObject());
        Require(
            g_forceStopArgument ==
            mw05::vehicle_stop::ForceStop);
        g_forceStopArgument = 0;
        Require(vehicle.ForceStopOn(
            mw05::vehicle_stop::ArrestedFreeRoam));
        Require(
            g_forceStopArgument ==
            mw05::vehicle_stop::ArrestedFreeRoam);
    }

    Require(!cpa::nfs::IsTerminalPursuitStatus(
        cpa::nfs::PursuitStatus::InitialChase));
    Require(!cpa::nfs::IsTerminalPursuitStatus(
        cpa::nfs::PursuitStatus::Cooldown));
    Require(cpa::nfs::IsTerminalPursuitStatus(
        cpa::nfs::PursuitStatus::Busted));
    Require(cpa::nfs::IsTerminalPursuitStatus(
        cpa::nfs::PursuitStatus::Evaded));
    Require(cpa::nfs::IsCompletedPursuit(
        cpa::nfs::PursuitStatus::InitialChase, true));
    Require(cpa::nfs::IsCompletedPursuit(
        cpa::nfs::PursuitStatus::Busted, false));
    Require(!cpa::nfs::IsCompletedPursuit(
        cpa::nfs::PursuitStatus::InitialChase, false));

    Require(
        cpa::SettingsLoader::ParseVirtualKey("1", 0) == '1');
    Require(
        cpa::SettingsLoader::ParseVirtualKey("h", 0) == 'H');
    Require(
        cpa::SettingsLoader::ParseVirtualKey("f12", 0) == VK_F12);
    Require(
        cpa::SettingsLoader::ParseVirtualKey(
            "NUMPAD4", 0) == VK_NUMPAD4);
    Require(
        cpa::SettingsLoader::ParseVirtualKey("0x31", 0) == '1');
    Require(
        cpa::SettingsLoader::ParseVirtualKey(
            "CTRL", 0) == VK_CONTROL);
    Require(
        cpa::SettingsLoader::ParseVirtualKey(
            "TAB", 0) == VK_TAB);
    Require(
        cpa::SettingsLoader::ParseVirtualKey(
            "invalid", VK_SPACE) == VK_SPACE);

    Require(cpa::SirenMath::ClampTimeScale(0.0f) == 1.0f);
    Require(cpa::SirenMath::ClampTimeScale(0.01f) == 0.0625f);
    Require(cpa::SirenMath::ClampTimeScale(8.0f) == 4.0f);
    Require(
        cpa::SirenMath::CalculatePitchCents(0, 1.0f) == 0);
    Require(
        cpa::SirenMath::CalculatePitchCents(
            100, 0.5f) == -1100);
    Require(
        cpa::SirenMath::CalculatePitchCents(
            100, 2.0f) == 1300);

    Require(
        mw05::address::function::BindCarSfxSiren ==
        0x004DEE80u);
    Require(
        mw05::address::function::UpdateCarSfxSiren ==
        0x004F03A0u);
    Require(
        mw05::address::function::CreateCarSfxSiren ==
        0x004F8750u);
    Require(
        mw05::address::function::AssignDefaultCarSfxMixers ==
        0x004D9010u);
    Require(
        mw05::address::vtable::CARSFX_Siren == 0x00899954u);
    Require(mw05::slot::CarSfxSirenMethodCount == 13u);
    Require(mw05::slot::CarSfxBind == 5u);
    Require(mw05::slot::CarSfxInitialize == 7u);
    Require(mw05::slot::CarSfxUpdateSound == 10u);
    Require(mw05::vehicle_light::PoliceRed == 0x1000u);
    Require(mw05::vehicle_light::PoliceBlue == 0x2000u);
    Require(mw05::vehicle_light::PoliceCentre == 0x4000u);
    Require(mw05::vehicle_light::PoliceAll == 0x7000u);

    mw05::SirenMixerControls sirenMixer{};
    sirenMixer.GetPackedVoiceControls() = 0xA5A55A5Au;
    sirenMixer.GetPackedAuxiliaryControl() = 0x12347FFFu;
    sirenMixer.SetSirenVolumePercent(100);
    Require(sirenMixer.GetPackedVoiceControls() == 0x7FFF0000u);
    Require(sirenMixer.GetPackedAuxiliaryControl() == 0x12340000u);
    Require(sirenMixer.GetPrimaryVoiceControl() == 0x7FFFu);
    Require(sirenMixer.GetSecondaryVoiceControl() == 0u);
    Require(sirenMixer.GetAuxiliaryVoiceControl() == 0u);
    sirenMixer.SetSirenVolumePercent(50);
    Require(sirenMixer.GetPackedVoiceControls() == 0x40000000u);
    Require(sirenMixer.GetPrimaryVoiceControl() == 0x4000u);
    sirenMixer.SetMuted();
    Require(sirenMixer.GetPackedVoiceControls() == 0u);
    Require(sirenMixer.GetPackedAuxiliaryControl() == 0x12340000u);

    cpa::PlayerAttachableAdapter attachable{};
    void* const owner = reinterpret_cast<void*>(0x500);
    cpa::native::IActivity* const pursuitActivity =
        reinterpret_cast<cpa::native::IActivity*>(0x600);
    cpa::native::IActivity* const soundActivity =
        reinterpret_cast<cpa::native::IActivity*>(0x700);
    attachable.SetComObject(owner);
    using AttachableActivityFn =
        bool(NFSMOD_THISCALL*)(
            cpa::PlayerAttachableAdapter*, void*);
    const auto nativeAttach =
        reinterpret_cast<AttachableActivityFn>(
            attachable.vtable[1]);
    const auto nativeDetach =
        reinterpret_cast<AttachableActivityFn>(
            attachable.vtable[2]);
    const auto nativeContains =
        reinterpret_cast<AttachableActivityFn>(
            attachable.vtable[3]);
    Require(nativeAttach(&attachable, pursuitActivity));
    Require(attachable.AttachActivity(pursuitActivity));
    Require(attachable.AttachActivity(soundActivity));
    Require(attachable.GetActivityCount() == 2);
    Require(nativeContains(&attachable, pursuitActivity));
    Require(attachable.ContainsActivity(soundActivity));
    Require(nativeDetach(&attachable, pursuitActivity));
    Require(!attachable.ContainsActivity(pursuitActivity));
    Require(attachable.GetActivityCount() == 1);
    attachable.SetComObject(reinterpret_cast<void*>(0x800));
    Require(attachable.GetActivityCount() == 0);
    Require(!attachable.ContainsActivity(soundActivity));

    cpa::PoliceTargetSelector targetSelector{};
    cpa::native::ISimable* const firstTarget =
        reinterpret_cast<cpa::native::ISimable*>(0x900);
    cpa::native::ISimable* const secondTarget =
        reinterpret_cast<cpa::native::ISimable*>(0xA00);
    Require(!targetSelector.ObserveNextKey(false));
    Require(targetSelector.ObserveNextKey(true));
    Require(!targetSelector.ObserveNextKey(true));
    Require(!targetSelector.ObserveNextKey(false));
    Require(targetSelector.RequestSwitch(
        firstTarget, secondTarget, 1234));
    Require(targetSelector.HasRequest());
    Require(!targetSelector.IsInProgress());
    targetSelector.MarkDispatched();
    Require(targetSelector.IsInProgress());
    Require(!targetSelector.CompleteIfMatches(firstTarget));
    Require(targetSelector.CompleteIfMatches(secondTarget));
    Require(!targetSelector.HasRequest());

    cpa::PlayerPursuitAiAdapter pursuitAi{nullptr};
    using PursuitAiPatrolFn =
        void(NFSMOD_THISCALL*)(
            cpa::PlayerPursuitAiAdapter*);
    using PursuitAiSetActiveFn =
        void(NFSMOD_THISCALL*)(
            cpa::PlayerPursuitAiAdapter*, bool);
    using PursuitAiStartFn =
        void(NFSMOD_THISCALL*)(
            cpa::PlayerPursuitAiAdapter*, void*, void*);
    const auto pursuitAiStart =
        reinterpret_cast<PursuitAiStartFn>(
            pursuitAi.vtable[
                static_cast<std::size_t>(
                    mw05::abi::IPursuitAISlot::StartPursuit)]);
    const auto pursuitAiPatrol =
        reinterpret_cast<PursuitAiPatrolFn>(
            pursuitAi.vtable[
                static_cast<std::size_t>(
                    mw05::abi::IPursuitAISlot::StartPatrol)]);
    const auto pursuitAiSetActive =
        reinterpret_cast<PursuitAiSetActiveFn>(
            pursuitAi.vtable[
                static_cast<std::size_t>(
                    mw05::abi::IPursuitAISlot::SetInPursuit)]);
    const auto pursuitAiEnd =
        reinterpret_cast<PursuitAiPatrolFn>(
            pursuitAi.vtable[
                static_cast<std::size_t>(
                    mw05::abi::IPursuitAISlot::EndPursuit)]);
    void* const adapterTarget =
        reinterpret_cast<void*>(0xA000);
    pursuitAiStart(
        &pursuitAi, adapterTarget, nullptr);
    pursuitAiPatrol(&pursuitAi);
    Require(!pursuitAi.inPursuit);
    pursuitAiStart(
        &pursuitAi, adapterTarget, nullptr);
    pursuitAiSetActive(&pursuitAi, false);
    Require(!pursuitAi.inPursuit);
    pursuitAiStart(
        &pursuitAi, adapterTarget, nullptr);
    pursuitAiEnd(&pursuitAi);
    Require(!pursuitAi.inPursuit);
    Require(pursuitAi.pursuitTarget == adapterTarget);
    pursuitAiStart(
        &pursuitAi, adapterTarget, nullptr);
    pursuitAi.SetNativePursuitRetention(true);
    pursuitAiEnd(&pursuitAi);
    Require(pursuitAi.inPursuit);
    Require(pursuitAi.IsNativePursuitEndDeferred());
    pursuitAiSetActive(&pursuitAi, false);
    Require(pursuitAi.inPursuit);
    pursuitAiPatrol(&pursuitAi);
    Require(pursuitAi.inPursuit);
    pursuitAi.ClearDeferredNativePursuitEnd();
    Require(!pursuitAi.IsNativePursuitEndDeferred());
    pursuitAi.SetNativePursuitRetention(false);
    pursuitAiEnd(&pursuitAi);
    Require(!pursuitAi.inPursuit);

    cpa::PursuitSession pursuit{};
    cpa::native::IVehicle* const player = reinterpret_cast<cpa::native::IVehicle*>(0x1000);
    cpa::native::ISimable* const racer = reinterpret_cast<cpa::native::ISimable*>(0x2000);
    cpa::native::ISimable* const otherRacer = reinterpret_cast<cpa::native::ISimable*>(0x3000);
    cpa::native::IPursuit* const nativePursuit = reinterpret_cast<cpa::native::IPursuit*>(0x4000);
    pursuit.SelectCandidate(racer, 7u);
    Require(pursuit.ReadStatus().phase == cpa::PolicePursuitPhase::Candidate);
    pursuit.BeginJoin(player, racer, 1234, 7u);
    Require(pursuit.IsJoining());
    Require(!pursuit.Activate(nativePursuit, otherRacer));
    pursuit.FailJoin();
    Require(pursuit.HasJoinFailed());
    pursuit.Reset();
    pursuit.SelectCandidate(racer, 7u);
    pursuit.BeginJoin(player, racer, 1234, 7u);
    Require(!pursuit.Activate(
        nativePursuit, racer, 8u));
    Require(pursuit.Activate(
        nativePursuit, racer, 7u));
    Require(pursuit.ReadStatus().activeWorldGeneration == 7u);
    Require(pursuit.IsActive());
    Require(pursuit.OwnsPursuit(nativePursuit));
    pursuit.SetCooldown(true);
    Require(pursuit.ReadStatus().phase == cpa::PolicePursuitPhase::Cooldown);
    pursuit.Finish();
    Require(!pursuit.IsActive());

    cpa::CPolicePursuitContinuation continuation{};
    const float racePosition[3] = {
        100.0f, 2.0f, 200.0f};
    continuation.Observe(
        racer, "is300", 2,
        racePosition, true, true);
    Require(continuation.HasObservedTarget());
    Require(continuation.Suspend(
        cpa::EPolicePursuitTransitionReason::
            RaceCompleted,
        4u, 1000u));
    Require(continuation.IsSuspended());
    Require(!continuation.BeginResolve(4u, 1100u));
    Require(continuation.BeginResolve(5u, 1200u));
    Require(continuation.IsResolving());
    const float nearbyPosition[3] = {
        120.0f, 2.0f, 220.0f};
    const float distantPosition[3] = {
        900.0f, 2.0f, 900.0f};
    Require(!continuation.Matches(
        racer, "different", distantPosition, 1.0f));
    Require(continuation.Matches(
        racer, "is300", nearbyPosition, 1000.0f));
    Require(continuation.Matches(
        otherRacer, "is300", nearbyPosition,
        1000.0f));
    Require(!continuation.Matches(
        otherRacer, "is300", distantPosition,
        1000.0f));
    Require(!continuation.Matches(
        otherRacer, "gto", nearbyPosition,
        1000.0f));
    Require(!continuation.HasResolveTimedOut(
        1300u, 500u));
    Require(continuation.HasResolveTimedOut(
        1800u, 500u));
    Require(continuation.MarkJoinPending(otherRacer));
    Require(continuation.IsJoinPending());
    Require(continuation.IsJoinedTarget(otherRacer));
    continuation.ReturnToResolve();
    Require(continuation.IsResolving());
    continuation.Complete();
    Require(!continuation.IsPending());

    cpa::CPolicePursuitContinuation sameWorldContinuation{};
    sameWorldContinuation.Observe(racer, "is300", 2, racePosition, true, true);
    Require(sameWorldContinuation.Suspend(cpa::EPolicePursuitTransitionReason::RaceExited, 7u, 1000u));
    Require(!sameWorldContinuation.BeginResolve(7u, 1100u));
    Require(sameWorldContinuation.BeginResolve(7u, 1200u, true));

    cpa::CWorldSystem world{};
    Require(!world.IsAvailable());
    world.Update(true, false, true);
    const auto firstWorld = world.GetGeneration();
    world.Update(true, false, false); // Results stop driving, not object lifetime.
    Require(!world.IsAvailable());
    Require(world.IsCurrentGeneration(firstWorld));
    world.Update(true, false, true);
    Require(world.GetGeneration() == firstWorld);
    Require(world.IsCurrentGeneration(firstWorld));
    world.Update(true, false, true);
    Require(world.GetGeneration() == firstWorld);
    world.Update(true, true, false);
    Require(!world.IsCurrentGeneration(firstWorld));
    const auto loadingGeneration = world.GetGeneration();
    world.Update(true, true, false);
    Require(world.GetGeneration() == loadingGeneration);
    world.Update(true, false, true);
    Require(world.IsAvailable());
    Require(!world.IsCurrentGeneration(firstWorld));

    cpa::CPolicePlayerLifecycle lifecycle{};
    cpa::SPolicePlayerFrameContext playerFrame{};
    void* bindingVtable[2]{nullptr, reinterpret_cast<void*>(&BindingFixtureGetSimable)};
    VehicleBindingFixture bindingFixture{bindingVtable};
    playerFrame.m_vehicle = cpa::CVehicle(reinterpret_cast<cpa::native::IVehicle*>(&bindingFixture));
    playerFrame.m_bPoliceRole = true;
    playerFrame.m_bDrivingSessionActive = true;
    Require(!lifecycle.ShouldRun(playerFrame));

    cpa::SPolicePlayerCoreCapabilities capabilities{};
    capabilities.m_bFindInterface = true;
    capabilities.m_bCopManagerUpdate = true;
    capabilities.m_bCopManagerAddVehicle = true;
    capabilities.m_bHudTick = true;
    lifecycle.SetCoreCapabilities(capabilities);
    Require(lifecycle.IsCoreReady());
    Require(lifecycle.ShouldRun(playerFrame));
    Require(lifecycle.BeginBinding(playerFrame.m_vehicle));
    Require(!lifecycle.BeginBinding(playerFrame.m_vehicle));
    lifecycle.EnterPatrol();
    Require(lifecycle.HoldsPoliceRole());
    Require(lifecycle.IsRuntimeActive());
    lifecycle.SetRaceActive(true);
    Require(lifecycle.WasRaceActive());
    lifecycle.EnterPursuit();
    Require(
        lifecycle.GetPhase() ==
        cpa::EPolicePlayerLifecyclePhase::Pursuit);
    lifecycle.Suspend();
    Require(lifecycle.HoldsPoliceRole());
    Require(!lifecycle.IsRuntimeActive());
    Require(!lifecycle.WasRaceActive());
    Require(lifecycle.BeginBinding(playerFrame.m_vehicle));
    const auto boundWorld = world.GetGeneration();
    lifecycle.Detach();
    Require(world.GetGeneration() == boundWorld);
    Require(!lifecycle.HoldsPoliceRole());
    Require(!lifecycle.IsRuntimeActive());

    capabilities.m_bCopManagerAddVehicle = false;
    lifecycle.SetCoreCapabilities(capabilities);
    Require(!lifecycle.IsCoreReady());
    Require(!lifecycle.ShouldRun(playerFrame));

    cpa::PoliceRaceController policeRace{};
    cpa::PoliceRaceRoster roster{};
    roster.opponents = 3;
    cpa::native::GRaceParameters* const event =
        reinterpret_cast<cpa::native::GRaceParameters*>(0x9000);
    auto raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Sprint),
        true, roster,
        cpa::PoliceRacePursuitState::None,
        100u);
    Require(raceUpdate.started);
    Require(policeRace.IsRunning());
    Require(policeRace.GetOpponentCount() == 3);

    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Sprint),
        true, roster,
        cpa::PoliceRacePursuitState::Busted,
        100u);
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Sprint),
        true, roster,
        cpa::PoliceRacePursuitState::Busted,
        3850u);
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Sprint),
        true, roster,
        cpa::PoliceRacePursuitState::None,
        3900u);

    roster.arrested = 3;
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Sprint),
        true, roster,
        cpa::PoliceRacePursuitState::Busted,
        5000u);
    Require(!raceUpdate.finalizeVictory);
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Sprint),
        true, roster,
        cpa::PoliceRacePursuitState::Busted,
        8750u);
    Require(!raceUpdate.finalizeVictory);
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Sprint),
        true, roster,
        cpa::PoliceRacePursuitState::None,
        8800u);
    Require(raceUpdate.finalizeVictory);
    policeRace.MarkFinalized();
    Require(
        policeRace.GetOutcome() ==
        cpa::PoliceRaceOutcome::Finalized);

    policeRace.Reset();
    roster = {};
    roster.opponents = 2;
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Circuit),
        true, roster,
        cpa::PoliceRacePursuitState::Active,
        10000u);
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Circuit),
        true, roster,
        cpa::PoliceRacePursuitState::Cooldown,
        10100u);
    Require(!raceUpdate.finalizeFailure);
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Circuit),
        true, roster,
        cpa::PoliceRacePursuitState::Active,
        10200u);
    Require(!raceUpdate.finalizeFailure);
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Circuit),
        true, roster,
        cpa::PoliceRacePursuitState::Evaded,
        10300u);
    Require(!raceUpdate.finalizeFailure);
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Circuit),
        true, roster,
        cpa::PoliceRacePursuitState::None,
        14050u);
    Require(!raceUpdate.finalizeFailure);

    policeRace.Reset();
    roster = {};
    roster.opponents = 3;
    roster.escaped = 1;
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Circuit),
        true, roster,
        cpa::PoliceRacePursuitState::None,
        15000u);
    Require(!raceUpdate.finalizeFailure);
    Require(policeRace.IsRunning());
    roster.arrested = 1;
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Circuit),
        true, roster,
        cpa::PoliceRacePursuitState::None,
        15100u);
    Require(!raceUpdate.finalizeFailure);
    roster.arrested = 2;
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Circuit),
        true, roster,
        cpa::PoliceRacePursuitState::None,
        15200u);
    Require(raceUpdate.finalizeFailure);
    Require(cpa::PoliceRaceController::SupportsMode(2));
    Require(cpa::PoliceRaceController::SupportsMode(5));
    Require(!cpa::PoliceRaceController::SupportsMode(-1));

    cpa::CPoliceRace raceEntity{};
    cpa::native::GRaceParameters* const secondEvent =
        reinterpret_cast<cpa::native::GRaceParameters*>(0x9100);
    Require(
        raceEntity.AddArrestedOpponent(
            event, otherRacer));
    Require(
        !raceEntity.AddArrestedOpponent(
            event, otherRacer));
    Require(
        raceEntity.IsArrestedOpponent(
            event, otherRacer));
    Require(
        raceEntity.GetArrestedOpponentCount() == 1);
    Require(
        !raceEntity.AddFinishedOpponent(
            event, otherRacer));
    Require(
        raceEntity.AddFinishedOpponent(
            event, racer));
    Require(
        !raceEntity.AddFinishedOpponent(
            event, racer));
    Require(
        raceEntity.IsFinishedOpponent(
            event, racer));
    Require(
        raceEntity.GetFinishedOpponentCount() == 1);
    Require(
        raceEntity.GetFinishedOpponent(0) == racer);
    Require(
        raceEntity.GetFinishedOpponent(1) == nullptr);
    Require(
        raceEntity.AddFinishedOpponent(
            secondEvent, otherRacer));
    Require(
        !raceEntity.IsArrestedOpponent(
            secondEvent, otherRacer));
    Require(
        raceEntity.GetArrestedOpponentCount() == 0);
    Require(
        !raceEntity.IsFinishedOpponent(
            secondEvent, racer));
    Require(
        raceEntity.IsFinishedOpponent(
            secondEvent, otherRacer));
    Require(
        raceEntity.ClassifyPursuit(nullptr) ==
        cpa::PoliceRacePursuitState::None);

    cpa::CPolicePursuitMusic pursuitMusic{};
    cpa::SPolicePursuitMusicContext musicContext{};
    void* const musicOperation =
        reinterpret_cast<void*>(0xB000);
    cpa::native::IPursuit* const secondNativePursuit =
        reinterpret_cast<cpa::native::IPursuit*>(0xC000);
    musicContext.m_pOperation = musicOperation;
    musicContext.m_pPursuit = nativePursuit;
    musicContext.m_pTarget = racer;
    musicContext.m_bRuntimeActive = true;
    musicContext.m_bJoinPending = true;
    musicContext.m_bRaceOperation = true;
    auto musicUpdate =
        pursuitMusic.Synchronize(musicContext);
    Require(!musicUpdate.m_bAcquire);
    Require(!pursuitMusic.IsAcquired());

    musicContext.m_bJoinPending = false;
    musicContext.m_bPursuitConfirmed = true;
    musicContext.m_bTargetInSight = true;
    musicContext.m_fDistanceToTargetSquared =
        160.0f * 160.0f;
    musicUpdate =
        pursuitMusic.Synchronize(musicContext);
    Require(musicUpdate.m_bAcquire);
    Require(musicUpdate.m_bMaintain);
    Require(musicUpdate.m_bPublish);
    Require(!musicUpdate.m_bRelease);
    Require(musicUpdate.m_bRaceOperation);
    Require(musicUpdate.m_bControlValid);
    Require(
        musicUpdate.m_nControl >= 0 &&
        musicUpdate.m_nControl <= 127);
    Require(musicUpdate.m_nControl >= 104);
    Require(pursuitMusic.IsAcquired());
    const int distantControl =
        musicUpdate.m_nControl;

    musicContext.m_fDistanceToTargetSquared =
        20.0f * 20.0f;
    musicContext.m_fArrestProgress = 0.8f;
    musicContext.m_fPoliceSpeed = 45.0f;
    musicContext.m_fTargetSpeed = 20.0f;
    musicUpdate =
        pursuitMusic.Synchronize(musicContext);
    Require(
        musicUpdate.m_nControl > distantControl);
    const int closeControl = musicUpdate.m_nControl;

    // Losing sight moves the control towards the quiet pursuit stems.  The
    // same native pursuit must then produce an explicit reacquisition edge
    // and recover promptly instead of remaining in the lost-target mix.
    musicContext.m_bTargetInSight = false;
    musicContext.m_bPursuitInCooldown = true;
    musicContext.m_fDistanceToTargetSquared =
        120.0f * 120.0f;
    musicContext.m_fArrestProgress = 0.0f;
    musicContext.m_fPoliceSpeed = 25.0f;
    musicContext.m_fTargetSpeed = 25.0f;
    for (int i = 0; i < 12; ++i) {
        musicUpdate =
            pursuitMusic.Synchronize(musicContext);
        Require(!musicUpdate.m_bReacquired);
    }
    const int lostControl = musicUpdate.m_nControl;
    Require(lostControl < closeControl);

    musicContext.m_bTargetInSight = true;
    musicContext.m_bPursuitInCooldown = false;
    musicContext.m_fDistanceToTargetSquared =
        50.0f * 50.0f;
    musicContext.m_fArrestProgress = 0.4f;
    musicContext.m_fPoliceSpeed = 40.0f;
    musicContext.m_fTargetSpeed = 20.0f;
    musicUpdate =
        pursuitMusic.Synchronize(musicContext);
    Require(musicUpdate.m_bReacquired);
    Require(musicUpdate.m_bTargetInSight);
    Require(!musicUpdate.m_bPursuitInCooldown);
    Require(musicUpdate.m_nControl > lostControl + 20);
    musicUpdate =
        pursuitMusic.Synchronize(musicContext);
    Require(!musicUpdate.m_bReacquired);

    // A completed target inside a police race retains the MusicFlow lease but
    // must not re-publish the terminal pursuit as active.
    musicContext.m_bPursuitConfirmed = false;
    musicContext.m_bKeepBetweenTargets = true;
    musicUpdate =
        pursuitMusic.Synchronize(musicContext);
    Require(musicUpdate.m_bMaintain);
    Require(!musicUpdate.m_bPublish);
    Require(!musicUpdate.m_bRelease);

    musicContext.m_pPursuit = secondNativePursuit;
    musicContext.m_pTarget = otherRacer;
    musicContext.m_bPursuitConfirmed = true;
    musicUpdate =
        pursuitMusic.Synchronize(musicContext);
    Require(!musicUpdate.m_bAcquire);
    Require(musicUpdate.m_bRebind);
    Require(musicUpdate.m_bPublish);
    Require(musicUpdate.m_nControl >= 104);
    Require(
        pursuitMusic.GetPursuit() ==
        secondNativePursuit);

    musicContext.m_bRuntimeActive = false;
    musicUpdate =
        pursuitMusic.Synchronize(musicContext);
    Require(musicUpdate.m_bRelease);
    Require(!pursuitMusic.IsAcquired());

    cpa::CPolicePursuitMusic freeRoamMusic{};
    musicContext = {};
    musicContext.m_pOperation = player;
    musicContext.m_pPursuit = nativePursuit;
    musicContext.m_pTarget = racer;
    musicContext.m_bRuntimeActive = true;
    musicContext.m_bPursuitConfirmed = true;
    musicUpdate =
        freeRoamMusic.Synchronize(musicContext);
    Require(musicUpdate.m_bAcquire);
    musicContext.m_bPursuitConfirmed = false;
    musicUpdate =
        freeRoamMusic.Synchronize(musicContext);
    Require(musicUpdate.m_bRelease);
    return 0;
}
