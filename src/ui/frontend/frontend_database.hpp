#pragma once
#include "platform/sdk.hpp"
#include "career/player_car_database.hpp"

#include <cstdint>

namespace cpa::nfs
{
// Borrowed profile identity, not an owning C++ UserProfile declaration.
class UserProfileView final
{
public:
    explicit UserProfileView(native::UserProfile* profile) :
        m_profile(profile)
    {
    }

    native::UserProfile* GetNativeObject() const
    {
        return m_profile;
    }

    bool ReadCurrentCar(std::uint32_t& key) const;
    bool SetCurrentCar(std::uint32_t key) const;
    bool ReadCurrentBin(unsigned& bin) const;
    PlayerCarDatabaseView GetCars() const;

private:
    native::UserProfile* m_profile = nullptr;
};

// Resolve on each frontend operation. Mode checks do not validate the entire
// embedded car database; callers that mutate it still use CareerCarContext.
class FrontendDatabaseView final
{
public:
    static FrontendDatabaseView Get();
    static FrontendDatabaseView CreateFromNative(native::FrontendDatabase* database);
    bool SelectCurrentCar(UserProfileView profile, std::uint32_t key) const;
    UserProfileView GetUserProfile() const;
    bool HasMenuMode(std::uint32_t mask) const;
    bool IsOfflineQuickRace() const;
    bool ReadMenuMode(std::uint32_t& mode) const;
    bool SetMenuMode(std::uint32_t mode) const;

private:
    native::FrontendDatabase* m_database = nullptr;
};
} // namespace cpa::nfs
