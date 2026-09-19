#pragma once

namespace cpa::nfs
{
// Runs the presentation callback after native standings initialization and
// refresh, including return from the Statistics page. No screen is retained.
bool InstallRaceResultsPresentation(void (*onStandingsRefreshed)());
}
