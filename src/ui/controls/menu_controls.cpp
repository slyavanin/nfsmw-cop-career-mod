#include "platform/sdk.hpp"
#include "ui/controls/menu_controls.hpp"
#include <NFSMODSDK/Game.MW05/Frontend/MenuFunctionsAbi.h>
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::runtime
{
namespace menu = mw05::abi::menu_functions;
using Profile = mw05::abi::MilestoneMenu;
using nfs::IconOption;
using nfs::GridMenuOption;

nfs::IconOption CMenuControls::CreateMenuIconOption(std::uint32_t icon, std::uint32_t label, std::uint32_t auxiliary)
{
    const auto allocate = menu::AllocateIconOption.Get();
    const auto construct = menu::ConstructIconOption.Get();
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(allocate)) || !GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(construct)
        ))
    {
        return IconOption();
    }
    auto* memory = static_cast<native::IconOption*>(allocate(mw05::layout::IconOptionSize));
    return IconOption(memory ? construct(memory, icon, label, auxiliary) : nullptr);
}

nfs::GridMenuOption CMenuControls::CreateGridMenuOption(std::uint32_t icon, std::uint32_t language)
{
    auto* option = static_cast<native::GridMenuOption*>(menu::AllocateGridOption(Profile::OptionSize));
    if (option)
    {
        menu::ConstructGridOption(option, icon, language);
    }
    return GridMenuOption(option);
}

} // namespace cpa::runtime
