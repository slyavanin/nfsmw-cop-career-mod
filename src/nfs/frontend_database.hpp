#pragma once

#include <cstdint>

namespace cpa::nfs
{
// Borrowed profile identity, not an owning C++ UserProfile declaration.
class UserProfileView final
{
public:
    explicit UserProfileView(void* profile) : m_profile(profile) {}
    void* GetNativeObject() const { return m_profile; }
    bool ReadCurrentCar(std::uint32_t& key) const;

private:
    void* m_profile = nullptr;
};

// Resolve on each frontend operation. Mode checks do not validate the entire
// embedded car database; callers that mutate it still use CareerCarContext.
class FrontendDatabaseView final
{
public:
    static FrontendDatabaseView Get();
    UserProfileView GetUserProfile() const;
    bool HasMenuMode(std::uint32_t mask) const;
    bool IsOfflineQuickRace() const;

private:
    std::uint8_t* m_database = nullptr;
};
} // namespace cpa::nfs
