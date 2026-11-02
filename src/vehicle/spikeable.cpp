#include "vehicle/spikeable.hpp"
#include "vehicle/vehicle.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/racer_tire_damage.hpp"

namespace cpa::nfs
{
using Profile = game::mw05::RacerTireDamage;

ISpikeableView ISpikeableView::Find(const IVehicleView& vehicle)
{
    return ISpikeableView(static_cast<native::ISpikeable*>(vehicle.FindInterface(Profile::SpikeableHandle)));
}

bool ISpikeableView::ReadTireDamage(unsigned wheel, unsigned char& state) const
{
    using Get = unsigned char(CPA_THISCALL*)(native::ISpikeable*, unsigned);
    const auto get = GameMemory::GetExecutableVirtualFunction<Get>(m_object, Profile::DamageSlot);
    if (wheel >= Profile::WheelCount || reinterpret_cast<std::uintptr_t>(get) !=
        GameMemory::Rebase(Profile::GetTireDamage) || !GameMemory::MatchesCode(
            Profile::GetTireDamage,
            Profile::GetTireDamageSignature
        ))
    {
        return false;
    }
    state = get(m_object, wheel);
    return true;
}

bool ISpikeableView::HasDamagedTires() const
{
    unsigned mask = 0;
    return ReadDamageMask(mask) && mask != 0;
}

bool ISpikeableView::ReadDamageMask(unsigned& mask) const
{
    mask = 0;
    unsigned result = 0;
    for (unsigned wheel = 0; wheel < Profile::WheelCount; ++wheel)
    {
        unsigned char state = 0;
        if (!ReadTireDamage(wheel, state))
        {
            return false;
        }
        if (state != 0)
        {
            result |= 1u << wheel;
        }
    }
    mask = result;
    return true;
}
} // namespace cpa::nfs
