#include "career/career_system.hpp"
#include "career/player_car_database.hpp"
#include "ui/frontend/frontend_database.hpp"
#include "career/frontend/police_milestones.hpp"
#include "game/game.hpp"

#include "career/police_fleet.hpp"
#include "career/frontend/frontend_career.hpp"
#include "career/police_career_profile.hpp"
#include "career/frontend/police_garage.hpp"
#include "platform/code_patch.hpp"
#include "platform/game_memory.hpp"
#include "game/game_hooks.hpp"
#include "game/police_hook_state.hpp"
#include "platform/mw05/constants.hpp"
#include "ui/dialogs/frontend_dialog.hpp"
#include "platform/mw05/native.hpp"
#include "game/police_configuration.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace cpa::runtime
{
using career::CFrontendCareer;
using career::CPoliceCareerProfile;

using namespace cpa::hooks;

void CCareerSystem::OnPoliceCareerProgressChanged(const career::PoliceCareerProgressEvent& event)
{
    if (!event.completedMilestones || event.identity != m_policeCareerProfile.GetActiveIdentity())
    {
        return;
    }
    career::NotifyMilestonesCompleted(event.completedMilestones);
    g_pGame->pPlatform->LogMessage("Police service milestones completed by confirmed player arrest");
}

void CCareerSystem::PrepareCarList(void* package)
{
    if (CFrontendCareer::IsCareerCarListPackage(package))
    {
        static constexpr std::size_t kLineCapacity = 512;
        char line[kLineCapacity]{};
        g_pGame->pCareer->GetPoliceCareerMenu().RefreshActiveProfile();
        if (HasActivePoliceCareer())
        {
            const auto policeState = m_policeCareerProfile.GetState();
            const auto result = m_frontendCareer.IssueUnlockedPoliceFleet(
                policeState.GetServiceBin(),
                policeState.nSelectedServiceCar,
                policeState.nSelectedRacerCar
            );
            if (result.garageReady)
            {
                m_policeCareerProfile.SynchronizeSelectedCars(result.racerCar, result.serviceCar);
            }
            if (result.profileUnavailable)
            {
                g_pGame->pPlatform->LogMessage("police fleet: career profile unavailable at car-list startup");
            }
            else if (result.garageCapacityBlocked)
            {
                wsprintfA(
                    line,
                    "police fleet: assignment blocked at career bin %u; garage database capacity is exhausted",
                    static_cast<unsigned>(result.currentBin)
                );
                g_pGame->pPlatform->LogMessage(line);
            }
            else
            {
                wsprintfA(
                    line,
                    "police garage with undercover cars: bin=%u unlocked=%u issued=%u existing=%u civilianRestored=%u "
                    "civilianVisible=%u unsupported=%u failed=%u selected=%u car=%X->%X branch(racer/service)=%X/%X "
                    "masks(i/e/u/f)=%X/%X/%X/%X",
                    static_cast<unsigned>(result.currentBin),
                    static_cast<unsigned>(result.unlocked),
                    static_cast<unsigned>(result.issued),
                    static_cast<unsigned>(result.alreadyIssued),
                    static_cast<unsigned>(result.civilianRestored),
                    static_cast<unsigned>(result.civilianAlreadyVisible),
                    static_cast<unsigned>(result.unsupported),
                    static_cast<unsigned>(result.failed),
                    result.serviceVehicleSelected ? 1u : 0u,
                    result.previousCar,
                    result.selectedCar,
                    result.racerCar,
                    result.serviceCar,
                    result.issuedVehicleMask,
                    result.existingVehicleMask,
                    result.unsupportedVehicleMask,
                    result.failedVehicleMask
                );
                g_pGame->pPlatform->LogMessage(line);
            }
        }
        else
        {
            const bool hasPoliceProfile = m_policeCareerProfile.HasActivePoliceProfile();
            const auto policeState = hasPoliceProfile ? m_policeCareerProfile.GetState() : CPoliceCareerProfile::SState{};
            const auto result = m_frontendCareer.HidePoliceFleetFromCareer(
                policeState.nSelectedRacerCar,
                policeState.nSelectedServiceCar
            );
            if (!result.profileUnavailable && hasPoliceProfile)
            {
                m_policeCareerProfile.SynchronizeSelectedCars(result.racerCar, result.serviceCar);
            }
            if (result.profileUnavailable)
            {
                g_pGame->pPlatform->LogMessage(
                    "police fleet isolation: career profile unavailable at car-list startup"
                );
            }
            else
            {
                wsprintfA(
                    line,
                    "ordinary garage restored: policeHidden=%u existingPoliceHidden=%u civilianRestored=%u "
                    "existingCivilian=%u unsupported=%u civilianSelected=%u car=%X->%X branch(racer/service)=%X/%X "
                    "masks(h/u)=%X/%X",
                    static_cast<unsigned>(result.hidden),
                    static_cast<unsigned>(result.alreadyHidden),
                    static_cast<unsigned>(result.civilianRestored),
                    static_cast<unsigned>(result.civilianAlreadyVisible),
                    static_cast<unsigned>(result.unsupported),
                    result.civilianSelected ? 1u : 0u,
                    result.previousCar,
                    result.selectedCar,
                    result.racerCar,
                    result.serviceCar,
                    result.hiddenVehicleMask,
                    result.unsupportedVehicleMask
                );
                g_pGame->pPlatform->LogMessage(line);
            }
        }
    }
}

void CCareerSystem::OnCarSelectRefresh(void* self)
{
    pGarage->PrepareRefresh(self);
    if (g_pGame->pPlatform->GetHooks().m_pCarSelectRefresh)
    {
        g_pGame->pPlatform->GetHooks().m_pCarSelectRefresh(self);
    }
    pGarage->OnRefresh(self);
}

void CCareerSystem::OnCarSelectNotify(
    void* self,
    std::uint32_t message,
    void* object,
    std::uint32_t param1,
    std::uint32_t param2
)
{
    if (pGarage->OnNotify(self, message))
    {
        return;
    }
    std::uint32_t soldKey = game::car_record::InvalidKey;
    if (message == game::feng_message::SellCar && HasActivePoliceCareer()
        && g_pGame->pPlatform->pMemory->IsReadable(self, game::layout::CarSelectSelectedNodeExtent))
    {
        auto* selected = game::GetField<void*>(self, game::layout::CarSelectSelectedNode);
        if (g_pGame->pPlatform->pMemory->IsReadable(selected, game::layout::CarSelectNodeSize))
        {
            soldKey = game::GetField<std::uint32_t>(selected, game::layout::CarSelectNodeKey);
        }
    }
    if (g_pGame->pPlatform->GetHooks().m_pCarSelectNotify)
    {
        g_pGame->pPlatform->GetHooks().m_pCarSelectNotify(self, message, object, param1, param2);
    }
    // Native keys can be reused after a sale. Only clear statistics when
    // the confirmed sale actually removed the service-car record.
    if (soldKey != game::car_record::InvalidKey)
    {
        const auto context = nfs::CareerCarContext::Resolve();
        nfs::CarRecordSnapshot remaining;
        if (context.userProfile && !nfs::UserProfileView(context.userProfile).GetCars().ReadCar(soldKey, remaining))
            m_policeCareerProfile.ClearVehicleArrests(soldKey);
    }
    pGarage->OnRefresh(self);
}
bool CCareerSystem::PreparePoliceBranch()
{
    if (!m_garage.IsReady())
    {
        g_pGame->pPlatform->LogMessage("Police Career blocked: garage/dealer adapters are unavailable");
        return false;
    }
    if (!m_policeCareerProfile.EnsureActivePoliceProfile())
    {
        return false;
    }
    const auto state = m_policeCareerProfile.GetState();
    const auto result = m_frontendCareer.IssueUnlockedPoliceFleet(
        state.GetServiceBin(), state.nSelectedServiceCar, state.nSelectedRacerCar);
    if (!result.garageReady)
    {
        char message[192]{};
        std::snprintf(
            message,
            sizeof(message),
            "Police garage unavailable: profile=%u capacity=%u unsupported=%X failed=%X",
            result.profileUnavailable ? 1u : 0u,
            result.garageCapacityBlocked ? 1u : 0u,
            result.unsupportedVehicleMask,
            result.failedVehicleMask);
        g_pGame->pPlatform->LogMessage(message);
        return false;
    }
    m_policeCareerProfile.SynchronizeSelectedCars(result.racerCar, result.serviceCar);
    return result.garageReady;
}

void CCareerSystem::RestoreRacerBranch()
{
    const bool hasProfile = m_policeCareerProfile.HasActivePoliceProfile();
    const auto state = hasProfile ? m_policeCareerProfile.GetState() : CPoliceCareerProfile::SState{};
    const auto result = m_frontendCareer.HidePoliceFleetFromCareer(state.nSelectedRacerCar, state.nSelectedServiceCar);
    if (!result.profileUnavailable && hasProfile)
    {
        m_policeCareerProfile.SynchronizeSelectedCars(result.racerCar, result.serviceCar);
    }
}

} // namespace cpa::runtime
