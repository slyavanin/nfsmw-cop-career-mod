#include "race/frontend/race_results.hpp"
#include "core/listeners.hpp"
#include "ui/feng/feng_package.hpp"
#include "platform/mw05/race_presentation.hpp"

#include "platform/calling_conventions.hpp"
#include "platform/function_detour.hpp"

namespace cpa::nfs
{
namespace
{
using Profile = game::mw05::RaceResults;
// Verified against speed.exe SHA256
// 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
// 5A19C0 refreshes the PostRace_Results table. Constructor 5A709D and
// notify calls 5A7377/5A73B0/5A73E3 pass only ECX; epilogue 5A1C79 is
// pop edi; pop esi; ret. Page 0 at +1E4 selects standings (5964A0).
FunctionDetour refresh;

Listeners<IRaceResultsListener>& GetObservers()
{
    static Listeners<IRaceResultsListener> listeners;
    return listeners;
}

void CPA_FASTCALL Refresh(void* screen, void*)
{
    reinterpret_cast<void(CPA_THISCALL*)(void*)>(refresh.trampoline)(screen);
    if (!GameMemory::IsReadable(screen, Profile::ScreenExtent))
    {
        return;
    }
    const auto* bytes = static_cast<const unsigned char*>(screen);
    const auto* name = *reinterpret_cast<const char* const*>(bytes + Profile::ScreenPackageName);
    constexpr auto& package = Profile::Package;
    if (GameMemory::IsReadable(name, sizeof(package)) && !lstrcmpiA(name, package) && *reinterpret_cast<const int*>(
            bytes + Profile::ScreenPage) == Profile::StandingsPage)
    {
        GetObservers().NotifyListeners(
            [](IRaceResultsListener& listener)
            {
                listener.OnRaceResultsRefreshed();
            }
        );
    }
}
}

bool RaceResultsScreen::InstallObserver()
{
    if (refresh.address)
    {
        return true;
    }
    return refresh.Attach(
        Profile::Refresh,
        reinterpret_cast<const void*>(&Refresh),
        Profile::RefreshSignature,
        sizeof(Profile::RefreshSignature)
    );
}

void RaceResultsScreen::AddListener(IRaceResultsListener* listener)
{
    GetObservers().AddListener(listener);
}

void RaceResultsScreen::RemoveListener(IRaceResultsListener* listener)
{
    GetObservers().RemoveListener(listener);
}

bool RaceResultsScreen::IsLoaded() const
{
    return CFEngPackage(Profile::Package).IsLoaded();
}

bool RaceResultsScreen::SetMetricHeading(const char* title, const char* count) const
{
    const CFEngPackage package(Profile::Package);
    bool ready = true;
    const auto text = [&](std::uint32_t hash, const char* value, float width, float scale)
    {
        ready = package.SetLiteralTextNode(hash, value) && ready;
        if (*value)
        {
            ready = package.FitTextWidth(hash, width, scale) && ready;
        }
    };
    text(Profile::Title, title, Profile::TitleWidth, Profile::TitleScale);
    text(Profile::TitleShadow, title, Profile::TitleWidth, Profile::TitleScale);
    text(Profile::PrimaryHeader, count, Profile::HeaderWidth, Profile::TextScale);
    text(Profile::SecondaryHeader, "", 1, Profile::TextScale);
    text(Profile::TimeHeader, "", 1, Profile::TextScale);
    for (const auto row : Profile::MetricRows)
    {
        package.SetObjectVisible(row, true);
    }
    package.SetObjectVisible(Profile::PrimaryHeader, true);
    return ready;
}

bool RaceResultsScreen::SetMetricRow(unsigned index, const char* label, const char* value, bool visible) const
{
    if (index >= RowCount)
    {
        return false;
    }
    const CFEngPackage package(Profile::Package);
    const auto rowHash = [index](std::uint32_t single, std::uint32_t multiple)
    {
        return index < Profile::SingleDigitRowCount ? single + index : multiple + index - Profile::SingleDigitRowCount;
    };
    const auto position = rowHash(Profile::PositionSingleDigit, Profile::PositionDoubleDigit);
    const auto name = rowHash(Profile::NameSingleDigit, Profile::NameDoubleDigit);
    const auto time = rowHash(Profile::TimeSingleDigit, Profile::TimeDoubleDigit);
    bool ready = true;
    const auto text = [&](std::uint32_t hash, const char* content, float width)
    {
        ready = package.SetLiteralTextNode(hash, content) && ready;
        if (*content)
        {
            ready = package.FitTextWidth(hash, width, Profile::TextScale) && ready;
        }
    };
    text(position, label, Profile::LabelWidth);
    text(name, "", 1);
    text(time, value, Profile::ValueWidth);
    package.SetObjectVisible(position, visible);
    package.SetObjectVisible(time, visible);
    return ready;
}
}
