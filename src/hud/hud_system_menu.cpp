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
using nfs::CarSelectNode;
using nfs::CarSelectListView;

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
    if (!package.IsValid() || !source.IsValid())
    {
        return false;
    }
    const auto clone = source.Clone(false);
    if (!clone.IsValid())
    {
        return false;
    }
    clone.SetNameHash(name);
    clone.ClearCachedObject();
    void* original = source.GetNativeObject();
    void* object = clone.GetNativeObject();
    void* next = game::Field<void*>(original, game::layout::FEObjectNext);
    game::Field<void*>(object, game::layout::FEObjectPrevious) = original;
    game::Field<void*>(object, game::layout::FEObjectNext) = next;
    game::Field<void*>(original, game::layout::FEObjectNext) = object;
    if (GameMemory::IsReadable(next, game::layout::FEObjectPrevious + sizeof(void*)))
    {
        game::Field<void*>(next, game::layout::FEObjectPrevious) = object;
    }
    if (game::Field<void*>(package.GetNativeObject(), game::layout::FEPackageObjectTail) == original)
    {
        game::Field<void*>(package.GetNativeObject(), game::layout::FEPackageObjectTail) = object;
    }
    ++game::Field<std::uint32_t>(package.GetNativeObject(), game::layout::FEPackageObjectCount);
    return package.FindObject(name).IsValid();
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
    if (!nfs::CarSelectView(screen).GetPackageName() || (!entries && count))
    {
        return false;
    }
    CarSelectNode pending{};
    pending.next = &pending;
    pending.previous = &pending;
    bool ready = true;
    for (std::size_t i = 0; i < count; ++i)
    {
        auto* node = static_cast<CarSelectNode*>(menu::AllocateCarSelectNode(sizeof(CarSelectNode)));
        if (!node)
        {
            ready = false;
            break;
        }
        *node = {};
        node->key = entries[i].key;
        node->locked = entries[i].locked;
        CarSelectListView(&pending).Append(node);
    }
    auto* sentinel = reinterpret_cast<CarSelectNode*>(
        static_cast<std::uint8_t*>(screen) + game::layout::CarSelectList);
    CarSelectListView(sentinel).Clear();
    game::Field<void*>(screen, game::layout::CarSelectSelectedNode) = nullptr;
    if (!ready)
    {
        CarSelectListView(&pending).Clear();
        return false;
    }
    while (pending.next != &pending)
    {
        CarSelectNode* node = pending.next;
        pending.next = node->next;
        node->next->previous = &pending;
        CarSelectListView(sentinel).Append(node);
    }
    return true;
}

} // namespace cpa::runtime
