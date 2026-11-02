#include "ui/frontend/map/frontend_map.hpp"
#include "platform/sdk.hpp"
#include <initializer_list>
#include <NFSMODSDK/Game.MW05/AudioObjects.h>
#include <NFSMODSDK/Game.MW05/Abi/MilestoneMenu.h>

namespace cpa::nfs
{
using Profile = mw05::abi::MilestoneMenu;

void MapInterpolatorView::SetDestination(const float (&position)[2]) const
{
    using Set = void(NFSMOD_THISCALL*)(native::MapInterpolator*, const float*);
    GameMemory::GetRebasedFunction<Set>(Profile::SetMapDestination)(m_object, position);
}

void MapInterpolatorView::SnapToDestination() const
{
    // Stock map refresh at 5481E3..548245: retain the target velocity.
    for (const auto axis : {std::size_t{0}, Profile::SecondAxis})
    {
        mw05::GetField<float>(m_object, axis) = mw05::GetField<float>(m_object, axis + Profile::AxisTarget);
        mw05::GetField<float>(m_object, axis + Profile::AxisCurrentVelocity) = mw05::GetField<float>(
            m_object,
            axis + Profile::AxisTargetVelocity
        );
        mw05::GetField<std::uint16_t>(m_object, axis + Profile::AxisState) = 0u;
    }
}

bool FrontendMapView::IsValid() const
{
    return GameMemory::IsReadable(m_object, Profile::MapState + sizeof(std::uint32_t));
}

void FrontendMapView::Setup(native::FrontendMapResource* resource) const
{
    using Setup = void(NFSMOD_THISCALL*)(native::FrontendMap*, unsigned, native::FrontendMapResource*, unsigned, unsigned);
    GameMemory::GetRebasedFunction<Setup>(Profile::SetupMap)(m_object, 0u, resource, 0u, 0u);
    mw05::GetField<std::uint8_t>(m_object, Profile::MapState) = 0u;
}

MapInterpolatorView FrontendMapView::GetZoom() const
{
    return MapInterpolatorView(
        reinterpret_cast<native::MapInterpolator*>(reinterpret_cast<std::uint8_t*>(m_object) + Profile::MapZoom)
    );
}

MapInterpolatorView FrontendMapView::GetPosition() const
{
    return MapInterpolatorView(
        reinterpret_cast<native::MapInterpolator*>(reinterpret_cast<std::uint8_t*>(m_object) + Profile::MapPosition)
    );
}

void FrontendMapView::Update() const
{
    if (!IsValid())
    {
        return;
    }
    using Update = void(NFSMOD_THISCALL*)(native::FrontendMap*);
    GameMemory::GetRebasedFunction<Update>(Profile::UpdateMap)(m_object);
}
} // namespace cpa::nfs
