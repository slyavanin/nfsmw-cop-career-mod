#pragma once
#include "career/player_car_database.hpp"

#include <cstdint>

namespace cpa::nfs
{
// Borrowed profile identity, not an owning C++ UserProfile declaration.
class UserProfileView final
{
public:
    explicit UserProfileView(
    void* profile) :
        m_profile(profile)
    {
    }
    void* GetNativeObject() const
    {
        return m_profile;
    }
    bool ReadCurrentCar(std::uint32_t& key) const;
    bool SetCurrentCar(std::uint32_t key) const;
    bool ReadCurrentBin(unsigned& bin) const;
    PlayerCarDatabaseView GetCars() const;

private:
    void* m_profile = nullptr;
};

// Resolve on each frontend operation. Mode checks do not validate the entire
// embedded car database; callers that mutate it still use CareerCarContext.
class FrontendDatabaseView final
{
public:
    static FrontendDatabaseView Get();
    static FrontendDatabaseView FromNative(void* database);
    bool SelectCurrentCar(UserProfileView profile, std::uint32_t key) const;
    UserProfileView GetUserProfile() const;
    bool HasMenuMode(std::uint32_t mask) const;
    bool IsOfflineQuickRace() const;
    bool ReadMenuMode(std::uint32_t& mode) const;
    bool SetMenuMode(std::uint32_t mode) const;

private:
    std::uint8_t* m_database = nullptr;
};
} // namespace cpa::nfs
