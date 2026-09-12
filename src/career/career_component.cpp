#include "career/career_component.hpp"

#include "campaign/police_fleet.hpp"
#include "career/frontend_career.hpp"
#include "career/police_career_profile.hpp"
#include "career/police_garage.hpp"
#include "core/code_patch.hpp"
#include "core/game_memory.hpp"
#include "hooks/game_hooks.hpp"
#include "hooks/police_hook_state.hpp"
#include "nfs/mw05/constants.hpp"
#include "nfs/frontend_dialog.hpp"
#include "nfs/mw05/native.hpp"
#include "runtime/types/police_configuration.hpp"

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

CareerComponent::CareerComponent(
    void (*log)(const char*),
    const SPoliceConfiguration& config,
    const SPoliceHookState& hooks
) :
    m_log(log),
    m_config(config),
    m_hooks(hooks)
{
}

bool CareerComponent::OnFEPackageStartup(void* package, void* gameInterface)
{
    if (GameMemory::IsReadable(package, game::layout::FEPackageName + sizeof(const char*)))
    {
        const char* packageName = game::Field<const char*>(package, game::layout::FEPackageName);
        if (GameMemory::IsReadable(packageName, sizeof("MainMenu.fng")) && lstrcmpiA(packageName, "MainMenu.fng") == 0)
        {
            m_policeCareerMenu.OnMainMenuPackageStartup();
            // Create the next option_N before FEPackage::Startup builds
            // renderer state. UIMain later binds this real package object
            // during BuildOptions, so the stock IconScroller owns all
            // position, scale, alpha and transition animation.
            if (m_mainMenuFramework.IsInstalled() && !m_mainMenuFramework.PreparePackageSlots(package))
            {
                m_log("MainMenu framework could not reserve pre-Startup slots");
            }
            // FEPackage::Startup runs on the frontend/main thread. Queue
            // the custom texture resource here instead of mutating the
            // ResourceFile list from the ASI initialization thread.
            if (m_lzcResourceLoaderInstalled)
            {
                m_lzcResourceLoader.EnsurePoliceCareerIconQueued();
            }
        }
    }
    if (CFrontendCareer::IsCareerCarListPackage(package))
    {
        static constexpr std::size_t kLineCapacity = 512;
        char line[kLineCapacity]{};
        m_policeCareerMenu.RefreshActiveProfile();
        if (m_policeCareerMenu.HasActivePoliceCareer())
        {
            const auto policeState = m_policeCareerProfile.State();
            const auto result = m_frontendCareer.IssueUnlockedPoliceFleet(
                policeState.ServiceBin(),
                policeState.nSelectedServiceCar,
                policeState.nSelectedRacerCar
            );
            if (!result.profileUnavailable)
            {
                m_policeCareerProfile.SynchronizeSelectedCars(result.racerCar, result.serviceCar);
            }
            if (result.profileUnavailable)
            {
                m_log("police fleet: career profile unavailable at car-list startup");
            }
            else if (result.garageCapacityBlocked)
            {
                wsprintfA(
                    line,
                    "police fleet: assignment blocked at career bin %u; garage database capacity is exhausted",
                    static_cast<unsigned>(result.currentBin)
                );
                m_log(line);
            }
            else
            {
                wsprintfA(
                    line,
                    "police garage isolated: bin=%u unlocked=%u issued=%u existing=%u civilianHidden=%u "
                    "existingHidden=%u unsupported=%u failed=%u selected=%u car=%X->%X branch(racer/service)=%X/%X "
                    "masks(i/e/u/f)=%X/%X/%X/%X",
                    static_cast<unsigned>(result.currentBin),
                    static_cast<unsigned>(result.unlocked),
                    static_cast<unsigned>(result.issued),
                    static_cast<unsigned>(result.alreadyIssued),
                    static_cast<unsigned>(result.civilianHidden),
                    static_cast<unsigned>(result.civilianAlreadyHidden),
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
                m_log(line);
            }
        }
        else
        {
            const bool hasPoliceProfile = m_policeCareerProfile.HasActivePoliceProfile();
            const auto policeState = hasPoliceProfile ? m_policeCareerProfile.State() : CPoliceCareerProfile::SState{};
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
                m_log("police fleet isolation: career profile unavailable at car-list startup");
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
                m_log(line);
            }
        }
    }
    const bool started = m_hooks.m_pFEPackageStartup ? m_hooks.m_pFEPackageStartup(package, gameInterface) : false;
    if (started && GameMemory::IsReadable(package, game::layout::FEPackageName + sizeof(const char*)))
    {
        const auto* name = game::Field<const char*>(package, game::layout::FEPackageName);
        if (GameMemory::IsReadable(name, sizeof("Car_Select.fng")))
        {
            nfs::CFrontendDialog::OnPackageReady(name);
            career::CPoliceGarage::OnPackageReady(name);
        }
    }
    if (started)
    {
        career::CPoliceGarage::DeliverPromotionMail();
    }
    return started;
}

void CareerComponent::OnCarSelectRefresh(void* self)
{
    career::CPoliceGarage::PrepareRefresh(self);
    if (m_hooks.m_pCarSelectRefresh)
    {
        m_hooks.m_pCarSelectRefresh(self);
    }
    career::CPoliceGarage::OnRefresh(self);
}

void CareerComponent::OnCarSelectNotify(
    void* self,
    std::uint32_t message,
    void* object,
    std::uint32_t param1,
    std::uint32_t param2
)
{
    if (career::CPoliceGarage::OnNotify(self, message))
    {
        return;
    }
    std::uint32_t soldKey = game::car_record::InvalidKey;
    if (message == game::feng_message::SellCar && m_policeCareerMenu.HasActivePoliceCareer() && GameMemory::IsReadable(
            self,
            game::layout::CarSelectSelectedNodeExtent
        ))
    {
        auto* selected = game::Field<void*>(self, game::layout::CarSelectSelectedNode);
        if (GameMemory::IsReadable(selected, game::layout::CarSelectNodeSize))
        {
            soldKey = game::Field<std::uint32_t>(selected, game::layout::CarSelectNodeKey);
        }
    }
    if (m_hooks.m_pCarSelectNotify)
    {
        m_hooks.m_pCarSelectNotify(self, message, object, param1, param2);
    }
    // Native keys can be reused after a sale. Only clear statistics when
    // the confirmed sale actually removed the service-car record.
    if (soldKey != game::car_record::InvalidKey && CFrontendCareer::PoliceVehicleIndex(soldKey) >=
        kPoliceFleetVehicleCount)
    {
        m_policeCareerProfile.ClearVehicleArrests(soldKey);
    }
    career::CPoliceGarage::OnRefresh(self);
}
} // namespace cpa::runtime
