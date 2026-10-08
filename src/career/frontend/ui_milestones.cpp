#include "frontend/frontend_screen.hpp"
#include "career/frontend/ui_milestones.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/audio_objects.hpp"
#include "platform/mw05/milestone_menu.hpp"

namespace cpa::nfs
{
using Profile = game::mw05::MilestoneMenu;

UIMilestonesView UIMilestonesView::CreateFromGrid(native::GridMenu* grid)
{
    return UIMilestonesView(
        reinterpret_cast<native::UIMilestones*>(reinterpret_cast<std::uint8_t*>(grid) - Profile::GridOffset)
    );
}

const char* UIMilestonesView::GetPackageName() const
{
    return FrontendScreenView(reinterpret_cast<native::FrontendScreen*>(m_object)).GetPackageName();
}

GridMenuView UIMilestonesView::GetGrid() const
{
    return GridMenuView(
        reinterpret_cast<native::GridMenu*>(reinterpret_cast<std::uint8_t*>(m_object) + Profile::GridOffset)
    );
}

FrontendMapView UIMilestonesView::GetMap() const
{
    return FrontendMapView(game::GetField<native::FrontendMap*>(m_object, Profile::Map));
}

native::FrontendMapResource* UIMilestonesView::GetMapResource() const
{
    return game::GetField<native::FrontendMapResource*>(m_object, Profile::MapResource);
}

unsigned UIMilestonesView::GetSelectedIndex(unsigned count) const
{
    const auto selected = game::GetField<native::GridMenuOption*>(m_object, Profile::Selected);
    for (unsigned i = 0; i < count; ++i)
    {
        if (selected && GetGrid().GetOption(i).GetNativeObject() == selected)
        {
            return i;
        }
    }
    return count;
}

void UIMilestonesView::SetTitleObject(std::uint32_t hash) const
{
    game::GetField<std::uint32_t>(m_object, Profile::TitleObject) = hash;
}

void UIMilestonesView::NotifyGrid(std::uint32_t message, void* object, std::uint32_t param1, std::uint32_t param2) const
{
    using Notify = void(CPA_THISCALL*)(void*, std::uint32_t, void*, std::uint32_t, std::uint32_t);
    GameMemory::GetRebasedFunction<Notify>(Profile::BaseNotify)(m_object, message, object, param1, param2);
}
} // namespace cpa::nfs
