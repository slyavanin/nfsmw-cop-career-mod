#pragma once
#include "platform/mw05/types.hpp"
#include <cstdint>
namespace cpa::nfs
{
// Borrowed views; screen lifetime/extent is checked by the native menu callback.
class BountyOptionView final
{
public:
    explicit BountyOptionView(
    native::BountyOption* object) :
        m_object(object)
    {
    }
    bool IsValid() const;
    bool IsLocked() const;
    unsigned GetEventIndex() const;

private:
    native::BountyOption* m_object;
};
class BountyScreenView final
{
public:
    explicit BountyScreenView(
    native::BountyScreen* object) :
        m_object(object)
    {
    }
    BountyOptionView GetSelectedOption() const;
    const char* GetPackageName() const;

private:
    native::BountyScreen* m_object;
};
class ReputationOverviewView final
{
public:
    explicit ReputationOverviewView(
    native::ReputationOverview* object) :
        m_object(object)
    {
    }
    void SetChallengeEligibility(bool eligible) const;
    const char* GetPackageName() const;

private:
    native::ReputationOverview* m_object;
};
} // namespace cpa::nfs
