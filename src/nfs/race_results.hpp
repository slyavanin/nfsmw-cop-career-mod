#pragma once

#include <cstddef>

namespace cpa::nfs
{
struct IRaceResultsListener
{
    virtual ~IRaceResultsListener() = default;
    virtual void OnRaceResultsRefreshed() = 0;
};
class RaceResultsScreen final
{
public:
    static constexpr unsigned RowCount = 11;
    static constexpr unsigned MetricRowCount = 4;
    // Notify after native standings initialization and refresh, including
    // return from Statistics. The screen pointer is never retained.
    static bool InstallObserver();
    static void AddListener(IRaceResultsListener* listener);
    static void RemoveListener(IRaceResultsListener* listener);
    bool IsLoaded() const;
    bool SetMetricHeading(const char* title, const char* count) const;
    bool SetMetricRow(unsigned index, const char* label, const char* value, bool visible) const;
};

}
