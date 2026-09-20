#pragma once
#include "platform/mw05/types.hpp"
namespace cpa::nfs
{
// Borrowed owner of native interfaces. No ownership or layout is reconstructed.
class SimObjectView final
{
public:
    explicit SimObjectView(
    native::SimObject* object) :
        m_object(object)
    {
    }
    native::SimInterface* FindInterface(native::InterfaceHandle* handle) const;

private:
    native::SimObject* m_object;
};
} // namespace cpa::nfs
