#include "ui/frontend/frontend_database.hpp"

#include "platform/game_memory.hpp"
#include "platform/mw05/car_record.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
bool UserProfileView::ReadCurrentCar(std::uint32_t& key) const
{
    if (!GameMemory::IsReadable(m_profile, game::layout::UserProfileCurrentCar + sizeof(std::uint32_t)))
    {
        return false;
    }
    key = game::GetField<std::uint32_t>(m_profile, game::layout::UserProfileCurrentCar);
    return true;
}

bool UserProfileView::SetCurrentCar(std::uint32_t key) const
{
    if (key == game::car_record::InvalidKey || !GameMemory::IsReadable(
            m_profile,
            game::layout::UserProfileCurrentCar + sizeof(std::uint32_t)
        ))
    {
        return false;
    }
    game::GetField<std::uint32_t>(m_profile, game::layout::UserProfileCurrentCar) = key;
    return true;
}

bool UserProfileView::ReadCurrentBin(unsigned& bin) const
{
    if (!GameMemory::IsReadable(m_profile, game::layout::UserProfileCurrentBin + 1u) || !game::GetField<std::uint8_t>(
            m_profile,
            0u
        ))
    {
        return false;
    }
    bin = game::GetField<std::uint8_t>(m_profile, game::layout::UserProfileCurrentBin);
    return true;
}

PlayerCarDatabaseView UserProfileView::GetCars() const
{
    const bool readable = GameMemory::IsReadable(
        m_profile,
        game::layout::UserProfilePlayerCarDatabase + game::layout::FEPlayerCarDatabaseSize
    );
    return PlayerCarDatabaseView(
        readable
            ? reinterpret_cast<native::PlayerCarDatabase*>(
                reinterpret_cast<std::uint8_t*>(m_profile) + game::layout::UserProfilePlayerCarDatabase)
            : nullptr
    );
}

FrontendDatabaseView FrontendDatabaseView::Get()
{
    FrontendDatabaseView result;
    auto** slot = reinterpret_cast<native::FrontendDatabase**>(GameMemory::Rebase(
        game::address::global::FrontendDatabase
    ));
    if (GameMemory::IsReadable(slot) && GameMemory::IsReadable(*slot, game::layout::FrontendDatabaseModeExtent))
    {
        result.m_database = *slot;
    }
    return result;
}

FrontendDatabaseView FrontendDatabaseView::CreateFromNative(native::FrontendDatabase* database)
{
    FrontendDatabaseView result;
    if (GameMemory::IsReadable(database, game::layout::FrontendDatabaseModeExtent))
    {
        result.m_database = database;
    }
    return result;
}

bool FrontendDatabaseView::SelectCurrentCar(UserProfileView profile, std::uint32_t carKey) const
{
    if (carKey == game::car_record::InvalidKey || !GameMemory::IsReadable(
            m_database,
            game::layout::FrontendDatabaseMinimumReadableSize
        ) || !GameMemory::IsReadable(
            profile.GetNativeObject(),
            game::layout::UserProfileCurrentCar + sizeof(std::uint32_t)
        ))
    {
        return false;
    }

    const std::uint32_t activePlayer = game::GetField<const std::uint32_t>(
        m_database,
        game::layout::FrontendDatabaseActivePlayer
    );
    if (activePlayer >= game::layout::FrontendDatabasePlayerCount)
    {
        return false;
    }
    const std::size_t activeCarOffset = game::layout::FrontendDatabasePlayerState + activePlayer *
                                        game::layout::FrontendDatabasePlayerStateStride +
                                        game::layout::FrontendDatabasePlayerStateCurrentCar;
    if (!GameMemory::IsReadable(m_database, activeCarOffset + sizeof(std::uint32_t)))
    {
        return false;
    }

    // Match the two writes made by the stock selector at speed.exe 0x57F620
    // and 0x57F632. The second location is the source used by frontend car
    // construction while no career race context is active.
    if (!profile.SetCurrentCar(carKey))
    {
        return false;
    }
    game::GetField<std::uint32_t>(m_database, activeCarOffset) = carKey;
    return true;
}

UserProfileView FrontendDatabaseView::GetUserProfile() const
{
    return UserProfileView(
        m_database ? game::GetField<native::UserProfile*>(m_database, game::layout::FrontendDatabaseUserProfile) : nullptr
    );
}

bool FrontendDatabaseView::HasMenuMode(std::uint32_t mask) const
{
    return m_database && (game::GetField<std::uint32_t>(m_database, game::layout::FrontendDatabaseMainMenuMode) & mask) ==
           mask;
}

bool FrontendDatabaseView::IsOfflineQuickRace() const
{
    // UIQRTrackOptions checks bits 3/6 for online/LAN (7BA7D0..7BA7E4).
    // UIMain's quick-race option sets bit 2 at 51AD2F; return from a quick
    // race restores it at 624232. High navigation bits do not change the role.
    return m_database && (game::GetField<std::uint32_t>(m_database, game::layout::FrontendDatabaseMainMenuMode) & 0x7Fu) ==
           0x04u;
}

bool FrontendDatabaseView::ReadMenuMode(std::uint32_t& mode) const
{
    if (!m_database)
    {
        return false;
    }
    mode = game::GetField<std::uint32_t>(m_database, game::layout::FrontendDatabaseMainMenuMode);
    return true;
}

bool FrontendDatabaseView::SetMenuMode(std::uint32_t mode) const
{
    if (!m_database)
    {
        return false;
    }
    game::GetField<std::uint32_t>(m_database, game::layout::FrontendDatabaseMainMenuMode) = mode;
    return true;
}
} // namespace cpa::nfs
