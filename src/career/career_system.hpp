#pragma once

#include "career/police_campaign.hpp"
#include "career/police_career.hpp"
#include "career/police_fleet.hpp"

#include "career/frontend/police_garage.hpp"
#include "career/frontend/police_career_menu.hpp"
#include "career/police_performance.hpp"
#include "career/promotion_messages.hpp"

#include "career/frontend/frontend_career.hpp"
#include "career/police_career_profile.hpp"

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa::runtime
{
using career::CFrontendCareer;
using career::CPoliceCareerProfile;

// Owns career persistence, progression and native garage operations.
class CCareerSystem final : public career::IPoliceCareerListener
{
    career::CPoliceGarage m_garage;
    career::CPoliceCareerMenu m_careerMenu;
    career::CPolicePerformance m_performance;
    PoliceCampaignDirector m_campaign;
    PoliceCareerProgression m_progression;
    PoliceFleetProgression m_fleet;
    bool m_policeCareerIntent = false;

public:
    career::CPoliceGarage* const pGarage = &m_garage;
    career::CPolicePerformance* const pPerformance = &m_performance;
    PoliceCampaignDirector* const pCampaign = &m_campaign;
    PoliceCareerProgression* const pProgression = &m_progression;
    PoliceFleetProgression* const pFleet = &m_fleet;
    CCareerSystem() = default;
    void OnPoliceCareerProgressChanged(const career::PoliceCareerProgressEvent& event) override;
    CCareerSystem(const CCareerSystem&) = delete;
    CCareerSystem& operator=(const CCareerSystem&) = delete;

    career::CareerPromotionMessages& GetPromotionMessages()
    {
        return m_promotionMessages;
    }

    career::CPoliceCareerMenu& GetPoliceCareerMenu()
    {
        return m_careerMenu;
    }

    CFrontendCareer& GetFrontendCareer()
    {
        return m_frontendCareer;
    }

    const CFrontendCareer& GetFrontendCareer() const
    {
        return m_frontendCareer;
    }

    CPoliceCareerProfile& GetPoliceCareerProfile()
    {
        return m_policeCareerProfile;
    }

    const CPoliceCareerProfile& GetPoliceCareerProfile() const
    {
        return m_policeCareerProfile;
    }

    bool HasPoliceCareerIntent() const
    {
        return m_policeCareerIntent;
    }
    bool HasActivePoliceCareer() const
    {
        return m_policeCareerIntent && m_policeCareerProfile.HasActivePoliceProfile();
    }
    void SetPoliceCareerIntent(
        bool selected)
    {
        m_policeCareerIntent = selected;
    }
    bool PreparePoliceBranch();
    void RestoreRacerBranch();

    void PrepareCarList(void* package);
    void OnCarSelectRefresh(void* self);
    void OnCarSelectNotify(void* self, std::uint32_t message, void* object, std::uint32_t param1, std::uint32_t param2);

private:
    CFrontendCareer m_frontendCareer;
    CPoliceCareerProfile m_policeCareerProfile;
    career::CareerPromotionMessages m_promotionMessages;
};
} // namespace cpa::runtime
