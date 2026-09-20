#include "career/race_bin.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/audio_objects.hpp"
#include "platform/mw05/career_race.hpp"
#include "platform/mw05/milestone_menu.hpp"
namespace cpa::nfs
{
using Profile = game::mw05::CareerRace;
using Menu = game::mw05::MilestoneMenu;
bool GRaceBinView::IsValid() const
{
    return GameMemory::IsReadable(m_object, Profile::BinSize);
}

GRaceBinView GRaceBinView::Find(
unsigned number)
{
    auto** slot = reinterpret_cast<void**>(GameMemory::Rebase(Profile::Database));
    if (
    !GameMemory::IsReadable(slot) || !GameMemory::IsReadable(*slot, Profile::DatabaseBinsExtent) ||
    !GameMemory::MatchesCode(Menu::FindBin, Menu::FindBinSignature))
        return GRaceBinView{};
    using FindBin = native::GRaceBin*(CPA_THISCALL*)(void*, unsigned);
    return GRaceBinView(GameMemory::RebasedFunction<FindBin>(Menu::FindBin)(*slot, number));
}

GRaceBinView GRaceBinView::FindForEvent(
native::GRaceParameters* parameters)
{
    if (!GameMemory::IsReadable(parameters, Profile::ParametersParent + sizeof(void*)))
        return GRaceBinView{};
    auto** slot = reinterpret_cast<void**>(GameMemory::Rebase(Profile::Database));
    if (!GameMemory::IsReadable(slot) || !GameMemory::IsReadable(*slot, Profile::DatabaseBinsExtent))
        return GRaceBinView{};
    const auto count = game::Field<std::uint32_t>(*slot, Profile::BinCount);
    auto* bins = game::Field<std::uint8_t*>(*slot, Profile::Bins);
    const auto* parent = game::Field<void*>(parameters, Profile::ParametersParent);
    if (!parent || !count || count > Profile::MaximumBins || !GameMemory::IsReadable(bins, count * Profile::BinSize))
        return GRaceBinView{};
    for (std::uint32_t i = 0; i < count; ++i)
    {
        auto* bin = bins + i * Profile::BinSize;
        if (game::Field<void*>(bin, Profile::BinParent) == parent)
            return GRaceBinView(reinterpret_cast<native::GRaceBin*>(bin));
    }
    return GRaceBinView{};
}

int GRaceBinView::GetNumber() const
{
    if (!IsValid() || !GameMemory::MatchesCode(Profile::BinNumber, Profile::BinNumberSignature))
        return 0;
    using Get = int(CPA_THISCALL*)(native::GRaceBin*);
    const int number = GameMemory::RebasedFunction<Get>(Profile::BinNumber)(m_object);
    return number >= 1 && number <= 15 ? number : 0;
}

bool GRaceBinView::RaceWinsComplete() const
{
    if (
    !IsValid() || !GameMemory::MatchesCode(Menu::RaceWins, Menu::RaceWinsSignature) ||
    !GameMemory::MatchesCode(Menu::RequiredRaceWins, Menu::RequiredRaceWinsSignature))
        return false;
    using Get = int(CPA_THISCALL*)(native::GRaceBin*);
    const int current = GameMemory::RebasedFunction<Get>(Menu::RaceWins)(m_object);
    const int required = GameMemory::RebasedFunction<Get>(Menu::RequiredRaceWins)(m_object);
    return required >= 0 && current >= required;
}

unsigned GRaceBinView::GetRivalRaceCount() const
{
    if (!IsValid() || !GameMemory::MatchesCode(Profile::RivalRaceCount, Profile::RivalRaceCountSignature))
        return 0u;
    using Get = unsigned(CPA_THISCALL*)(native::GRaceBin*);
    const auto count = GameMemory::RebasedFunction<Get>(Profile::RivalRaceCount)(m_object);
    return count <= Profile::MaximumRivalRaces ? count : 0u;
}

std::uint32_t GRaceBinView::GetRivalRaceKey(
unsigned index) const
{
    if (index >= GetRivalRaceCount() || !GameMemory::MatchesCode(Profile::RivalRaceKey, Profile::RivalRaceKeySignature))
        return 0u;
    using Get = std::uint32_t(CPA_THISCALL*)(native::GRaceBin*, unsigned);
    return GameMemory::RebasedFunction<Get>(Profile::RivalRaceKey)(m_object, index);
}
} // namespace cpa::nfs
