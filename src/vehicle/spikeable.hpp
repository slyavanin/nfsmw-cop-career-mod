#pragma once
#include "platform/mw05/types.hpp"
namespace cpa::nfs
{
class IVehicleView;
class ISpikeableView final
{
public:
    static ISpikeableView Find(const IVehicleView& vehicle);
    bool ReadTireDamage(unsigned wheel, unsigned char& state) const;
    bool HasDamagedTires() const;

private:
    explicit ISpikeableView(
    native::ISpikeable* object) :
        m_object(object)
    {
    }
    native::ISpikeable* m_object;
};
} // namespace cpa::nfs
