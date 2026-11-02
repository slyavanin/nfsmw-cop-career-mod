#include "career/career_race_database.hpp"
#include "career/race_bin.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/AudioObjects.h>
#include <NFSMODSDK/Game.MW05/Abi/CareerRace.h>
#include <NFSMODSDK/Game.MW05/Abi/MilestoneMenu.h>

namespace cpa::nfs
{
using Profile = mw05::abi::CareerRace;
using Menu = mw05::abi::MilestoneMenu;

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
    using Get = int(NFSMOD_THISCALL*)(native::GRaceBin*);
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
    using Get = int(NFSMOD_THISCALL*)(native::GRaceBin*);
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
    using Get = int(NFSMOD_THISCALL*)(native::GRaceBin*);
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
    using Count = unsigned(NFSMOD_THISCALL*)(native::GRaceBin*);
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
    using Get = unsigned(NFSMOD_THISCALL*)(native::GRaceBin*);
    const auto count = GameMemory::GetRebasedFunction<Get>(Profile::RivalRaceCount)(m_object);
    return count <= Profile::MaximumRivalRaces ? count : 0u;
}

std::uint32_t GRaceBinView::GetRivalRaceKey(unsigned index) const
{
    if (index >= GetRivalRaceCount() || !GameMemory::MatchesCode(Profile::RivalRaceKey, Profile::RivalRaceKeySignature))
    {
        return 0u;
    }
    using Get = std::uint32_t(NFSMOD_THISCALL*)(native::GRaceBin*, unsigned);
    return GameMemory::GetRebasedFunction<Get>(Profile::RivalRaceKey)(m_object, index);
}
} // namespace cpa::nfs
