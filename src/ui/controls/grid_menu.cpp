#include "ui/controls/grid_menu.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/AudioObjects.h>
#include <NFSMODSDK/Game.MW05/Abi/MilestoneMenu.h>

namespace cpa::nfs
{
using Profile = mw05::abi::MilestoneMenu;
// Call only from a validated live screen callback after the menu installer
// verifies the native entrypoints. A transition invalidates all these views.
GridMenuOptionView GridMenuView::GetOption(unsigned index) const
{
    using Get = native::GridMenuOption*(NFSMOD_THISCALL*)(native::GridMenu*, int);
    return GridMenuOptionView(GameMemory::GetRebasedFunction<Get>(Profile::GridOption)(m_object, static_cast<int>(index)));
}

void GridMenuView::Clear() const
{
    using ClearGrid = void(NFSMOD_THISCALL*)(native::GridMenu*);
    GameMemory::GetRebasedFunction<ClearGrid>(Profile::ClearGrid)(m_object);
}

void GridMenuView::Refresh() const
{
    using RefreshGrid = void(NFSMOD_THISCALL*)(native::GridMenu*);
    GameMemory::GetRebasedFunction<RefreshGrid>(Profile::RefreshGrid)(m_object);
}

void GridMenuView::AddOption(GridMenuOptionView option) const
{
    using Add = void(NFSMOD_THISCALL*)(native::GridMenu*, native::GridMenuOption*);
    if (option.GetNativeObject())
    {
        GameMemory::GetRebasedFunction<Add>(Profile::AddOption)(m_object, option.GetNativeObject());
    }
}

void GridMenuView::Select(int index) const
{
    using SelectOption = void(NFSMOD_THISCALL*)(native::GridMenu*, int);
    GameMemory::GetRebasedFunction<SelectOption>(Profile::SelectOption)(m_object, index);
}
} // namespace cpa::nfs
