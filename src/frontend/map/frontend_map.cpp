#include "frontend/map/frontend_map.hpp"
#include "platform/game_memory.hpp"
#include <initializer_list>
#include "platform/calling_conventions.hpp"
#include "platform/mw05/audio_objects.hpp"
#include "platform/mw05/milestone_menu.hpp"

namespace cpa::nfs
{
using Profile = game::mw05::MilestoneMenu;

void MapInterpolatorView::SetDestination(const float (&position)[2]) const
{
    using Set = void(CPA_THISCALL*)(native::MapInterpolator*, const float*);
    GameMemory::RebasedFunction<Set>(Profile::SetMapDestination)(m_object, position);
}

void MapInterpolatorView::SnapToDestination() const
{
    // Stock map refresh at 5481E3..548245: retain the target velocity.
    for (const auto axis : {std::size_t{0}, Profile::SecondAxis})
    {
        game::Field<float>(m_object, axis) = game::Field<float>(m_object, axis + Profile::AxisTarget);
        game::Field<float>(m_object, axis + Profile::AxisCurrentVelocity) = game::Field<float>(
            m_object,
            axis + Profile::AxisTargetVelocity
        );
        game::Field<std::uint16_t>(m_object, axis + Profile::AxisState) = 0u;
    }
}

bool FrontendMapView::IsValid() const
{
    return GameMemory::IsReadable(m_object, Profile::MapState + sizeof(std::uint32_t));
}

void FrontendMapView::Setup(native::FrontendMapResource* resource) const
{
    using Setup = void(CPA_THISCALL*)(native::FrontendMap*, unsigned, native::FrontendMapResource*, unsigned, unsigned);
    GameMemory::RebasedFunction<Setup>(Profile::SetupMap)(m_object, 0u, resource, 0u, 0u);
    game::Field<std::uint8_t>(m_object, Profile::MapState) = 0u;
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
    using Update = void(CPA_THISCALL*)(native::FrontendMap*);
    GameMemory::RebasedFunction<Update>(Profile::UpdateMap)(m_object);
}
} // namespace cpa::nfs
