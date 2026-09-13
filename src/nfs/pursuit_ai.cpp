#include "nfs/pursuit_ai.hpp"

#include "nfs/mw05/layouts.hpp"
#include "nfs/vehicle.hpp"

#include <cstdint>

namespace cpa::nfs
{
IPursuitAIView::NativeType* IPursuitAIView::GetNativeObject() const
{
    return m_object;
}

IVehicleAIView IPursuitAIView::GetVehicleAI() const
{
    return IVehicleAIView(
        m_object
            ? reinterpret_cast<native::IVehicleAI*>(
                reinterpret_cast<std::uint8_t*>(m_object) - game::layout::AiCopPursuitInterfaceDelta)
            : nullptr
    );
}

void IPursuitAIView::StartPursuit(
    StartPursuitFunction original,
    native::AITarget* target,
    native::ISimable* simable
) const
{
    // The caller supplies the validated trampoline to avoid re-entering its hook.
    if (m_object && original)
    {
        original(m_object, target, simable);
    }
}
} // namespace cpa::nfs
