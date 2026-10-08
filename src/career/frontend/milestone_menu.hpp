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

std::uint32_t GetInGameMilestoneIcon(MilestoneIcon icon);

class MilestoneOverviewScreen final
{
public:
    explicit MilestoneOverviewScreen(const char* package) :
        m_package(package)
    {
    }

    void SetMilestones(const char* title, unsigned completed, unsigned required) const;
    void SetExperience(const char* label, std::uint32_t current, std::uint32_t required) const;
    void SetChecks(bool milestonesComplete, bool experienceComplete) const;

private:
    const char* m_package;
};

struct MilestoneMenuPresentation final
{
    // Nine medal slots in the native package; assignment count is caller-owned.
    static constexpr unsigned Capacity = 9u;
    std::array<bool, Capacity> completed{};
    MilestoneIcon icon = MilestoneIcon::Arrest;
    unsigned locationBin = 0u;
    char title[128]{};
    char description[768]{};
    char status[128]{};
    char progress[128]{};
};

struct MilestoneMenuCallbacks final
{
    bool (*active)() = nullptr;
    // Read-only presentation; may be requested for each option during Build.
    void (*present)(unsigned index, MilestoneMenuPresentation& model) = nullptr;
    // true transfers focus or starts a transition; the screen may be destroyed.
    bool (*select)(unsigned index, const char* package) = nullptr;
    bool (*warrant)(unsigned opponentBin, bool raceWinsComplete) = nullptr;
    void (*overview)(const char* package, unsigned opponentBin) = nullptr;
    void (*bounty)(const char* package, std::uint32_t event) = nullptr;
    unsigned count = 0u;
    // Preview only. The caller advances any location rotation after launch.
    std::uint32_t (*location)(unsigned opponentBin) = nullptr;
};

// Relocate/resume or leave the safehouse at an event, without creating a
// native offender pursuit. The caller owns the subsequent gameplay scenario.
bool LaunchPursuitLocation(const char* package, std::uint32_t event);

bool InstallMilestoneMenu(const MilestoneMenuCallbacks& callbacks);
} // namespace cpa::nfs
