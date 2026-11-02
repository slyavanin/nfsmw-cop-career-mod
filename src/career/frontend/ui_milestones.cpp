#include "ui/feng/frontend_screen.hpp"
#include "career/frontend/ui_milestones.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/AudioObjects.h>
#include <NFSMODSDK/Game.MW05/Abi/MilestoneMenu.h>

namespace cpa::nfs
{
using Profile = mw05::abi::MilestoneMenu;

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
    return FrontendMapView(mw05::GetField<native::FrontendMap*>(m_object, Profile::Map));
}

native::FrontendMapResource* UIMilestonesView::GetMapResource() const
{
    return mw05::GetField<native::FrontendMapResource*>(m_object, Profile::MapResource);
}

unsigned UIMilestonesView::GetSelectedIndex(unsigned count) const
{
    const auto selected = mw05::GetField<native::GridMenuOption*>(m_object, Profile::Selected);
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
    mw05::GetField<std::uint32_t>(m_object, Profile::TitleObject) = hash;
}

void UIMilestonesView::NotifyGrid(std::uint32_t message, void* object, std::uint32_t param1, std::uint32_t param2) const
{
    using Notify = void(NFSMOD_THISCALL*)(void*, std::uint32_t, void*, std::uint32_t, std::uint32_t);
    GameMemory::GetRebasedFunction<Notify>(Profile::BaseNotify)(m_object, message, object, param1, param2);
}
} // namespace cpa::nfs
