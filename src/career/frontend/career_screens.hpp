#pragma once
#include <cstdint>
namespace cpa::nfs
{
// Borrowed views; screen lifetime/extent is checked by the native menu callback.
class BountyOptionView final
{
public:
    explicit BountyOptionView(
    void* object) :
        m_object(object)
    {
    }
    bool IsValid() const;
    bool IsLocked() const;
    unsigned GetEventIndex() const;

private:
    void* m_object;
};
class BountyScreenView final
{
public:
    explicit BountyScreenView(
    void* object) :
        m_object(object)
    {
    }
    BountyOptionView GetSelectedOption() const;
    const char* GetPackageName() const;

private:
    void* m_object;
};
class ReputationOverviewView final
{
public:
    explicit ReputationOverviewView(
    void* object) :
        m_object(object)
    {
    }
    void SetChallengeEligibility(bool eligible) const;
    const char* GetPackageName() const;

private:
    void* m_object;
};
} // namespace cpa::nfs
