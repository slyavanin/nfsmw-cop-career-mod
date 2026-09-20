#pragma once
#include "platform/mw05/types.hpp"
namespace cpa::nfs
{
// Borrowed cursor owned by a vehicle. Unlike RoadNavigation, never constructs
// or destroys native state and cannot survive a world transition.
class RoadNavigationView final
{
public:
    explicit RoadNavigationView(
    native::RoadNavigation* object = nullptr) :
        m_object(object)
    {
    }
    bool ReadStreetSpeechId(int& street) const;

private:
    native::RoadNavigation* m_object;
};
} // namespace cpa::nfs
