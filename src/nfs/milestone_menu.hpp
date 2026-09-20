#pragma once

#include <array>
#include <cstdint>

namespace cpa::nfs
{
enum class MilestoneIcon
{
    Arrest,
    QuickArrest,
    Heat,
    Completed
};
std::uint32_t InGameMilestoneIcon(MilestoneIcon icon);

class MilestoneOverviewScreen final
{
public:
    explicit MilestoneOverviewScreen(
    const char* package) :
        m_package(package)
    {
    }
    void SetMilestones(const char* title, unsigned completed, unsigned required) const;
    void SetExperience(const char* label, std::uint32_t current, std::uint32_t required) const;

private:
    const char* m_package;
};

struct MilestoneMenuPresentation final
{
    static constexpr unsigned Count = 5u;
    std::array<bool, Count> completed{};
    unsigned locationBin = 0u;
    char title[128]{};
    char description[768]{};
    char status[128]{};
    char progress[128]{};
};

struct MilestoneMenuCallbacks final
{
    bool (*active)() = nullptr;
    void (*present)(unsigned index, MilestoneMenuPresentation& model) = nullptr;
    bool (*select)(unsigned index, const char* package) = nullptr;
    bool (*warrant)(unsigned opponentBin, bool raceWinsComplete) = nullptr;
    void (*overview)(const char* package, unsigned opponentBin) = nullptr;
    void (*bounty)(const char* package, std::uint32_t event) = nullptr;
};

bool LaunchPolicePursuitEvent(const char* package, std::uint32_t event);
bool LaunchMilestonePursuit(const char* package, unsigned opponentBin);
void SetPoliceOverviewChecks(const char* package, bool milestonesComplete, bool experienceComplete);

bool InstallMilestoneMenu(const MilestoneMenuCallbacks& callbacks);
} // namespace cpa::nfs
