#include "hud/hud_system.hpp"
#include "platform/mw05/menu_functions.hpp"
#include "platform/mw05/native.hpp"
#include "platform/mw05/frontend_dialog.hpp"
#include "career/frontend/car_select.hpp"

namespace cpa::runtime
{
namespace menu = nfs::mw05::menu_functions;
using Profile = game::mw05::MilestoneMenu;
using nfs::IconOptionView;
using nfs::GridMenuOptionView;

nfs::IconOptionView CHudSystem::CreateMenuIconOption(std::uint32_t icon, std::uint32_t label, std::uint32_t auxiliary)
{
    const auto allocate = menu::AllocateIconOption.Get();
    const auto construct = menu::ConstructIconOption.Get();
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(allocate)) || !GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(construct)
        ))
    {
        return IconOptionView();
    }
    auto* memory = static_cast<native::IconOption*>(allocate(game::layout::IconOptionSize));
    return IconOptionView(memory ? construct(memory, icon, label, auxiliary) : nullptr);
}

nfs::GridMenuOptionView CHudSystem::CreateGridMenuOption(std::uint32_t icon, std::uint32_t language)
{
    auto* option = static_cast<native::GridMenuOption*>(menu::AllocateGridOption(Profile::OptionSize));
    if (option)
    {
        menu::ConstructGridOption(option, icon, language);
    }
    return GridMenuOptionView(option);
}

bool CHudSystem::CloneMenuObjectAfter(nfs::FEPackageView package, nfs::FEObjectView source, std::uint32_t name)
{
    return package.CloneObjectAfter(source, name);
}
std::uint32_t CHudSystem::CreateOkDialog(
    const char* ownerPackage, const char* text, std::uint32_t okResponse, std::uint32_t dismissResponse)
{
    // An empty override selects Dialog.fng or InGameDialog.fng for the current flow.
    // A request ID acknowledges the request, not visibility of the screen.
    return menu::CreateOkDialog(
        ownerPackage, "", 1u, game::mw05::FrontendDialog::OkLanguage,
        okResponse, dismissResponse, "%s", text
    );
}

std::uint32_t CHudSystem::CreateYesNoDialog(
    const char* ownerPackage, const char* text, std::uint32_t yesResponse, std::uint32_t noResponse, std::uint32_t dismissResponse)
{
    // Direct-text equivalent of stock call 0x007C1AE5; select No initially.
    return menu::CreateYesNoDialog(
        ownerPackage, "", 1u, game::dialog::YesLanguageHash, game::dialog::NoLanguageHash,
        yesResponse, noResponse, dismissResponse, 1u, "%s", text
    );
}

bool CHudSystem::ReplaceCarSelectCatalog(void* screen, const nfs::CarSelectEntry* entries, std::size_t count)
{
    return nfs::CarSelectView(screen).ReplaceCatalog(entries, count);
}

} // namespace cpa::runtime
