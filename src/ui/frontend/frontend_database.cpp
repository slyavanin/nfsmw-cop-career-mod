#include "ui/frontend/frontend_database.hpp"

#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Abi/CarRecord.h>
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
bool UserProfileView::ReadCurrentCar(std::uint32_t& key) const
{
    if (!GameMemory::IsReadable(m_profile, mw05::layout::UserProfileCurrentCar + sizeof(std::uint32_t)))
    {
        return false;
    }
    key = mw05::GetField<std::uint32_t>(m_profile, mw05::layout::UserProfileCurrentCar);
    return true;
}

bool UserProfileView::SetCurrentCar(std::uint32_t key) const
{
    if (key == mw05::car_record::InvalidKey || !GameMemory::IsReadable(
            m_profile,
            mw05::layout::UserProfileCurrentCar + sizeof(std::uint32_t)
        ))
    {
        return false;
    }
    mw05::GetField<std::uint32_t>(m_profile, mw05::layout::UserProfileCurrentCar) = key;
    return true;
}

bool UserProfileView::ReadCurrentBin(unsigned& bin) const
{
    if (!GameMemory::IsReadable(m_profile, mw05::layout::UserProfileCurrentBin + 1u) || !mw05::GetField<std::uint8_t>(
            m_profile,
            0u
        ))
    {
        return false;
    }
    bin = mw05::GetField<std::uint8_t>(m_profile, mw05::layout::UserProfileCurrentBin);
    return true;
}

PlayerCarDatabaseView UserProfileView::GetCars() const
{
    const bool readable = GameMemory::IsReadable(
        m_profile,
        mw05::layout::UserProfilePlayerCarDatabase + mw05::layout::FEPlayerCarDatabaseSize
    );
    return PlayerCarDatabaseView(
        readable
            ? reinterpret_cast<native::PlayerCarDatabase*>(
                reinterpret_cast<std::uint8_t*>(m_profile) + mw05::layout::UserProfilePlayerCarDatabase)
            : nullptr
    );
}

FrontendDatabaseView FrontendDatabaseView::Get()
{
    FrontendDatabaseView result;
    auto** slot = reinterpret_cast<native::FrontendDatabase**>(GameMemory::Rebase(
        mw05::address::global::FrontendDatabase
    ));
    if (GameMemory::IsReadable(slot) && GameMemory::IsReadable(*slot, mw05::layout::FrontendDatabaseModeExtent))
    {
        result.m_database = *slot;
    }
    return result;
}

FrontendDatabaseView FrontendDatabaseView::CreateFromNative(native::FrontendDatabase* database)
{
    FrontendDatabaseView result;
    if (GameMemory::IsReadable(database, mw05::layout::FrontendDatabaseModeExtent))
    {
        result.m_database = database;
    }
    return result;
}

bool FrontendDatabaseView::SelectCurrentCar(UserProfileView profile, std::uint32_t carKey) const
{
    if (carKey == mw05::car_record::InvalidKey || !GameMemory::IsReadable(
            m_database,
            mw05::layout::FrontendDatabaseMinimumReadableSize
        ) || !GameMemory::IsReadable(
            profile.GetNativeObject(),
            mw05::layout::UserProfileCurrentCar + sizeof(std::uint32_t)
        ))
    {
        return false;
    }

    const std::uint32_t activePlayer = mw05::GetField<const std::uint32_t>(
        m_database,
        mw05::layout::FrontendDatabaseActivePlayer
    );
    if (activePlayer >= mw05::layout::FrontendDatabasePlayerCount)
    {
        return false;
    }
    const std::size_t activeCarOffset = mw05::layout::FrontendDatabasePlayerState + activePlayer *
                                        mw05::layout::FrontendDatabasePlayerStateStride +
                                        mw05::layout::FrontendDatabasePlayerStateCurrentCar;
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
    mw05::GetField<std::uint32_t>(m_database, activeCarOffset) = carKey;
    return true;
}

UserProfileView FrontendDatabaseView::GetUserProfile() const
{
    return UserProfileView(
        m_database ? mw05::GetField<native::UserProfile*>(m_database, mw05::layout::FrontendDatabaseUserProfile) : nullptr
    );
}

bool FrontendDatabaseView::HasMenuMode(std::uint32_t mask) const
{
    return m_database && (mw05::GetField<std::uint32_t>(m_database, mw05::layout::FrontendDatabaseMainMenuMode) & mask) ==
           mask;
}

bool FrontendDatabaseView::IsOfflineQuickRace() const
{
    // UIQRTrackOptions checks bits 3/6 for online/LAN (7BA7D0..7BA7E4).
    // UIMain's quick-race option sets bit 2 at 51AD2F; return from a quick
    // race restores it at 624232. High navigation bits do not change the role.
    return m_database && (mw05::GetField<std::uint32_t>(m_database, mw05::layout::FrontendDatabaseMainMenuMode) & 0x7Fu) ==
           0x04u;
}

bool FrontendDatabaseView::ReadMenuMode(std::uint32_t& mode) const
{
    if (!m_database)
    {
        return false;
    }
    mode = mw05::GetField<std::uint32_t>(m_database, mw05::layout::FrontendDatabaseMainMenuMode);
    return true;
}

bool FrontendDatabaseView::SetMenuMode(std::uint32_t mode) const
{
    if (!m_database)
    {
        return false;
    }
    mw05::GetField<std::uint32_t>(m_database, mw05::layout::FrontendDatabaseMainMenuMode) = mode;
    return true;
}
} // namespace cpa::nfs
