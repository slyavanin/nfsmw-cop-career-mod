#include "frontend/grid_menu.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/audio_objects.hpp"
#include "platform/mw05/milestone_menu.hpp"

namespace cpa::nfs
{
using Profile = game::mw05::MilestoneMenu;
// Call only from a validated live screen callback after the menu installer
// verifies the native entrypoints. A transition invalidates all these views.
GridMenuOptionView GridMenuOptionView::Create(std::uint32_t icon, std::uint32_t language)
{
    using Allocate = void*(CPA_CDECL*)(std::size_t);
    using Construct = native::GridMenuOption*(CPA_THISCALL*)(native::GridMenuOption*, std::uint32_t, std::uint32_t);
    auto* option = static_cast<native::GridMenuOption*>(GameMemory::RebasedFunction<Allocate>(Profile::AllocateOption)(
        Profile::OptionSize
    ));
    if (option)
    {
        GameMemory::RebasedFunction<Construct>(Profile::ConstructOption)(option, icon, language);
    }
    return GridMenuOptionView(option);
}

GridMenuOptionView GridMenuView::GetOption(unsigned index) const
{
    using Get = native::GridMenuOption*(CPA_THISCALL*)(native::GridMenu*, int);
    return GridMenuOptionView(GameMemory::RebasedFunction<Get>(Profile::GridOption)(m_object, static_cast<int>(index)));
}

void GridMenuView::Clear() const
{
    using ClearGrid = void(CPA_THISCALL*)(native::GridMenu*);
    GameMemory::RebasedFunction<ClearGrid>(Profile::ClearGrid)(m_object);
}

void GridMenuView::Refresh() const
{
    using RefreshGrid = void(CPA_THISCALL*)(native::GridMenu*);
    GameMemory::RebasedFunction<RefreshGrid>(Profile::RefreshGrid)(m_object);
}

void GridMenuView::AddOption(GridMenuOptionView option) const
{
    using Add = void(CPA_THISCALL*)(native::GridMenu*, native::GridMenuOption*);
    if (option.GetNativeObject())
    {
        GameMemory::RebasedFunction<Add>(Profile::AddOption)(m_object, option.GetNativeObject());
    }
}

void GridMenuView::Select(int index) const
{
    using SelectOption = void(CPA_THISCALL*)(native::GridMenu*, int);
    GameMemory::RebasedFunction<SelectOption>(Profile::SelectOption)(m_object, index);
}
} // namespace cpa::nfs
