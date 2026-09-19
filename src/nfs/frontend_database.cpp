#include "nfs/frontend_database.hpp"

#include "core/game_memory.hpp"
#include "nfs/mw05/native.hpp"

namespace cpa::nfs
{
bool UserProfileView::ReadCurrentCar(std::uint32_t& key) const
{
    if (!GameMemory::IsReadable(m_profile, game::layout::UserProfileCurrentCar + sizeof(std::uint32_t)))
    {
        return false;
    }
    key = game::Field<std::uint32_t>(m_profile, game::layout::UserProfileCurrentCar);
    return true;
}

FrontendDatabaseView FrontendDatabaseView::Get()
{
    FrontendDatabaseView result;
    auto** slot = reinterpret_cast<std::uint8_t**>(GameMemory::Rebase(game::address::global::FrontendDatabase));
    if (GameMemory::IsReadable(slot) && GameMemory::IsReadable(*slot, game::layout::FrontendDatabaseModeExtent))
    {
        result.m_database = *slot;
    }
    return result;
}

UserProfileView FrontendDatabaseView::GetUserProfile() const
{
    return UserProfileView(
        m_database ? game::Field<void*>(m_database, game::layout::FrontendDatabaseUserProfile) : nullptr
    );
}

bool FrontendDatabaseView::HasMenuMode(std::uint32_t mask) const
{
    return m_database && (game::Field<std::uint32_t>(m_database, game::layout::FrontendDatabaseMainMenuMode) & mask) ==
           mask;
}

bool FrontendDatabaseView::IsOfflineQuickRace() const
{
    // UIQRTrackOptions checks bits 3/6 for online/LAN (7BA7D0..7BA7E4).
    // UIMain's quick-race option sets bit 2 at 51AD2F; return from a quick
    // race restores it at 624232. High navigation bits do not change the role.
    return m_database &&
        (game::Field<std::uint32_t>(m_database, game::layout::FrontendDatabaseMainMenuMode) & 0x7Fu) == 0x04u;
}
} // namespace cpa::nfs
