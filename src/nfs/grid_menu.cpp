#include "nfs/grid_menu.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/audio_objects.hpp"
#include "nfs/mw05/milestone_menu.hpp"
namespace cpa::nfs
{
using Profile = game::mw05::MilestoneMenu;
// Call only from a validated live screen callback after the menu installer
// verifies the native entrypoints. A transition invalidates all these views.
GridMenuOptionView GridMenuOptionView::Create(
std::uint32_t icon, std::uint32_t language)
{
    using Allocate = void*(CPA_CDECL*)(std::size_t);
    using Construct = void*(CPA_THISCALL*)(void*, std::uint32_t, std::uint32_t);
    void* option = GameMemory::RebasedFunction<Allocate>(Profile::AllocateOption)(Profile::OptionSize);
    if (option)
        GameMemory::RebasedFunction<Construct>(Profile::ConstructOption)(option, icon, language);
    return GridMenuOptionView(option);
}
GridMenuOptionView GridMenuView::GetOption(
unsigned index) const
{
    using Get = void*(CPA_THISCALL*)(void*, int);
    return GridMenuOptionView(GameMemory::RebasedFunction<Get>(Profile::GridOption)(m_object, static_cast<int>(index)));
}
void GridMenuView::Clear() const
{
    using ClearGrid = void(CPA_THISCALL*)(void*);
    GameMemory::RebasedFunction<ClearGrid>(Profile::ClearGrid)(m_object);
}
void GridMenuView::Refresh() const
{
    using RefreshGrid = void(CPA_THISCALL*)(void*);
    GameMemory::RebasedFunction<RefreshGrid>(Profile::RefreshGrid)(m_object);
}
void GridMenuView::AddOption(
GridMenuOptionView option) const
{
    using Add = void(CPA_THISCALL*)(void*, void*);
    if (option.GetNativeObject())
        GameMemory::RebasedFunction<Add>(Profile::AddOption)(m_object, option.GetNativeObject());
}
void GridMenuView::Select(
int index) const
{
    using SelectOption = void(CPA_THISCALL*)(void*, int);
    GameMemory::RebasedFunction<SelectOption>(Profile::SelectOption)(m_object, index);
}
UIMilestonesView UIMilestonesView::FromGrid(
void* grid)
{
    return UIMilestonesView(static_cast<std::uint8_t*>(grid) - Profile::GridOffset);
}
const char* UIMilestonesView::GetPackageName() const
{
    return game::Field<const char*>(m_object, Profile::Package);
}
GridMenuView UIMilestonesView::GetGrid() const
{
    return GridMenuView(static_cast<std::uint8_t*>(m_object) + Profile::GridOffset);
}
unsigned UIMilestonesView::GetSelectedIndex(
unsigned count) const
{
    const auto selected = game::Field<void*>(m_object, Profile::Selected);
    for (unsigned i = 0; i < count; ++i)
        if (selected && GetGrid().GetOption(i).GetNativeObject() == selected)
            return i;
    return count;
}
void UIMilestonesView::SetTitleObject(
std::uint32_t hash) const
{
    game::Field<std::uint32_t>(m_object, Profile::TitleObject) = hash;
}
void UIMilestonesView::NotifyGrid(
std::uint32_t message, void* object, std::uint32_t param1, std::uint32_t param2) const
{
    using Notify = void(CPA_THISCALL*)(void*, std::uint32_t, void*, std::uint32_t, std::uint32_t);
    GameMemory::RebasedFunction<Notify>(Profile::BaseNotify)(m_object, message, object, param1, param2);
}
} // namespace cpa::nfs
