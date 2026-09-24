#pragma once
#include "platform/mw05/types.hpp"

namespace cpa::nfs
{
class IVehicleView;

// Borrowed interface, distinct from IRigidBody. No native layout is declared.
class IRigidVehicleView final
{
public:
    explicit IRigidVehicleView(native::IRigidVehicle* object) :
        m_object(object)
    {
    }

    static IRigidVehicleView Find(const IVehicleView& vehicle);

    native::IRigidVehicle* GetNativeObject() const
    {
        return m_object;
    }

    bool ReadInvulnerability(int& state) const;

private:
    native::IRigidVehicle* m_object;
};
} // namespace cpa::nfs
