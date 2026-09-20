#pragma once

#include <cstddef>

namespace cpa::nfs
{
class RaceResultsScreen final
{
public:
    static constexpr unsigned RowCount = 11;
    static constexpr unsigned MetricRowCount = 4;
    bool IsLoaded() const;
    bool SetMetricHeading(const char* title, const char* count) const;
    bool SetMetricRow(unsigned index, const char* label, const char* value, bool visible) const;
};

// Runs the presentation callback after native standings initialization and
// refresh, including return from the Statistics page. No screen is retained.
bool InstallRaceResultsPresentation(void (*onStandingsRefreshed)());
}
