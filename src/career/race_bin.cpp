#include "career/career_race_database.hpp"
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

GRaceBinView GRaceBinView::Find(unsigned number)
{
    return CareerRaceDatabaseView::Get().FindBin(number);
}

GRaceBinView GRaceBinView::FindForEvent(native::GRaceParameters* parameters)
{
    return CareerRaceDatabaseView::Get().FindBinForEvent(parameters);
}

bool GRaceBinView::IsValid() const
{
    return GameMemory::IsReadable(m_object, Profile::BinSize);
}

int GRaceBinView::GetNumber() const
{
    if (!IsValid() || !GameMemory::MatchesCode(Profile::BinNumber, Profile::BinNumberSignature))
    {
        return 0;
    }
    using Get = int(CPA_THISCALL*)(native::GRaceBin*);
    const int number = GameMemory::GetRebasedFunction<Get>(Profile::BinNumber)(m_object);
    return number >= 1 && number <= 15 ? number : 0;
}

bool GRaceBinView::AreRaceWinsComplete() const
{
    int current = 0;
    int required = 0;
    return ReadRaceWins(current) && ReadRequiredRaceWins(required) && current >= required;
}

bool GRaceBinView::ReadRaceWins(int& wins) const
{
    wins = 0;
    if (!IsValid() || !GameMemory::MatchesCode(Menu::RaceWins, Menu::RaceWinsSignature))
    {
        return false;
    }
    using Get = int(CPA_THISCALL*)(native::GRaceBin*);
    const int value = GameMemory::GetRebasedFunction<Get>(Menu::RaceWins)(m_object);
    if (value < 0)
    {
        return false;
    }
    wins = value;
    return true;
}

bool GRaceBinView::ReadRequiredRaceWins(int& wins) const
{
    wins = 0;
    if (!IsValid() || !GameMemory::MatchesCode(Menu::RequiredRaceWins, Menu::RequiredRaceWinsSignature))
    {
        return false;
    }
    using Get = int(CPA_THISCALL*)(native::GRaceBin*);
    const int value = GameMemory::GetRebasedFunction<Get>(Menu::RequiredRaceWins)(m_object);
    if (value < 0)
    {
        return false;
    }
    wins = value;
    return true;
}

bool GRaceBinView::ReadRivalRaceKeys(std::vector<std::uint32_t>& keys) const
{
    keys.clear();
    if (!IsValid() || !GameMemory::MatchesCode(Profile::RivalRaceCount, Profile::RivalRaceCountSignature) || !
        GameMemory::MatchesCode(Profile::RivalRaceKey, Profile::RivalRaceKeySignature))
    {
        return false;
    }
    using Count = unsigned(CPA_THISCALL*)(native::GRaceBin*);
    const auto count = GameMemory::GetRebasedFunction<Count>(Profile::RivalRaceCount)(m_object);
    if (count > Profile::MaximumRivalRaces)
    {
        return false;
    }
    for (unsigned i = 0; i < count; ++i)
    {
        const auto key = GetRivalRaceKey(i);
        if (!key)
        {
            keys.clear();
            return false;
        }
        keys.push_back(key);
    }
    return true;
}

unsigned GRaceBinView::GetRivalRaceCount() const
{
    if (!IsValid() || !GameMemory::MatchesCode(Profile::RivalRaceCount, Profile::RivalRaceCountSignature))
    {
        return 0u;
    }
    using Get = unsigned(CPA_THISCALL*)(native::GRaceBin*);
    const auto count = GameMemory::GetRebasedFunction<Get>(Profile::RivalRaceCount)(m_object);
    return count <= Profile::MaximumRivalRaces ? count : 0u;
}

std::uint32_t GRaceBinView::GetRivalRaceKey(unsigned index) const
{
    if (index >= GetRivalRaceCount() || !GameMemory::MatchesCode(Profile::RivalRaceKey, Profile::RivalRaceKeySignature))
    {
        return 0u;
    }
    using Get = std::uint32_t(CPA_THISCALL*)(native::GRaceBin*, unsigned);
    return GameMemory::GetRebasedFunction<Get>(Profile::RivalRaceKey)(m_object, index);
}
} // namespace cpa::nfs
