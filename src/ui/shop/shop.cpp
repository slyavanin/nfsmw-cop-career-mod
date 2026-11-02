#include "platform/sdk.hpp"
#include "ui/shop/shop.hpp"
#include <NFSMODSDK/Game.MW05/Frontend/ShopAbi.h>
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <NFSMODSDK/Game.MW05/Frontend/IconScroller.h>
#include <NFSMODSDK/Game.MW05/Frontend/FEngManager.h>
#include <NFSMODSDK/Game.MW05/Frontend/FEngPackage.h>
#include <NFSMODSDK/Game.MW05/Frontend/FrontendScreen.h>
#include <NFSMODSDK/Game.MW05/Career/PlayerCarDatabase.h>
#include <cstdio>
#include <algorithm>
#include <NFSMODSDK/Game.MW05/Resource/StringHash.h>

namespace cpa::nfs
{
namespace
{
namespace abi = mw05::abi::shop;
using ScreenMethod = void(NFSMOD_THISCALL*)(void*);
using NotifyMethod = void(NFSMOD_THISCALL*)(void*, std::uint32_t, void*, std::uint32_t, std::uint32_t);
constexpr const char* CategoryPackage = "CustomizeCategory.fng";
const char* Package(void* screen) { return CShop::GetPackageName(screen); }
void SetCartPosition(const char* package, std::uint32_t hash, float x, float y, bool rightAligned = false)
{
    const auto node = FEngManager::Get().FindPackage(package).FindObject(hash);
    if (!node.IsValid()) return;
    using Get = void(NFSMOD_CDECL*)(void*, float*, float*);
    using Set = void(NFSMOD_CDECL*)(void*, float, float);
    if (rightAligned)
    {
        float width = 0, height = 0;
        GameMemory::GetRebasedFunction<Get>(mw05::address::function::FEngGetObjectSize)(
            node.GetNativeObject(), &width, &height);
        x -= width;
    }
    // Stock cart row layout 0x7A5C80 uses top-left coordinates, not centres.
    GameMemory::GetRebasedFunction<Set>(mw05::address::function::FEngSetObjectTopLeft)(node.GetNativeObject(), x, y);
}

void SetCartVisibility(const char* package, std::uint32_t hash, bool visible)
{
    const auto node = nfs::FEngManager::Get().FindPackage(package).FindObject(hash);
    if (!node.IsValid()) return;
    // Change only this node: recursively showing the row group would reveal
    // all 25 authored rows and overwrite their original child visibility.
    auto& flags = mw05::GetField<std::uint32_t>(node.GetNativeObject(), mw05::layout::FEObjectFlags);
    flags = (visible ? flags & ~mw05::layout::FEObjectHidden : flags | mw05::layout::FEObjectHidden)
        | abi::VisibilityDirty;
}
}

CShop* CShop::s_active = nullptr;

bool CShop::Install(ShopClient& client, ShopCategories categories)
{
    if (s_active) return s_active == this && m_client == &client &&
        m_categories.category == categories.category && m_categories.performance == categories.performance &&
        m_categories.cart == categories.cart;
    if (!GameMemory::MatchesCode(abi::CartFactory, abi::CartFactorySignature) ||
        !GameMemory::MatchesCode(abi::CartSetup, abi::CartSetupSignature) ||
        !GameMemory::MatchesCode(abi::PerformanceFactory, abi::PerformanceFactorySignature) ||
        !GameMemory::MatchesCode(abi::CategoryFactory, abi::CategoryFactorySignature) ||
        !GameMemory::MatchesCode(abi::MainCategories, abi::MainSignature) ||
        !GameMemory::MatchesCode(abi::SubSetup, abi::SetupSignature) ||
        !GameMemory::MatchesCode(abi::OptionConstructor, abi::OptionSignature) ||
        !GameMemory::MatchesCode(abi::CategoryNotify, abi::CategoryNotifySignature)) return false;
    const auto* options = reinterpret_cast<const std::uintptr_t*>(GameMemory::Rebase(abi::OptionVTable));
    const auto* screens = reinterpret_cast<const std::uintptr_t*>(GameMemory::Rebase(abi::SubVTable));
    const auto& expectedOptions = abi::ExpectedOptionMethods;
    const auto& expectedScreens = abi::ExpectedScreenMethods;
    if (!GameMemory::IsReadable(options, sizeof(expectedOptions)) || !GameMemory::IsReadable(screens, sizeof(expectedScreens))) return false;
    for (std::size_t i = 0; i < m_optionVTable.size(); ++i)
    {
        if (options[i] != GameMemory::Rebase(expectedOptions[i])) return false;
        m_optionVTable[i] = reinterpret_cast<void*>(options[i]);
    }
    for (std::size_t i = 0; i < m_screenVTable.size(); ++i)
    {
        if (screens[i] != GameMemory::Rebase(expectedScreens[i])) return false;
        m_screenVTable[i] = reinterpret_cast<void*>(screens[i]);
    }
    const auto* cart = reinterpret_cast<const std::uintptr_t*>(GameMemory::Rebase(abi::CartVTable));
    if (!GameMemory::IsReadable(cart, sizeof(abi::CartMethods))) return false;
    for (std::size_t i = 0; i < m_cartVTable.size(); ++i)
    {
        if (cart[i] != GameMemory::Rebase(abi::CartMethods[i])) return false;
        m_cartVTable[i] = reinterpret_cast<void*>(cart[i]);
    }
    m_cartVTable[0] = reinterpret_cast<void*>(&DestroyCart);
    m_cartVTable[1] = reinterpret_cast<void*>(&NotifyCart);
    m_cartVTable[3] = reinterpret_cast<void*>(&RefreshCart);
    m_optionVTable[1] = reinterpret_cast<void*>(&React);
    m_screenVTable[0] = reinterpret_cast<void*>(&Destroy);
    m_screenVTable[1] = reinterpret_cast<void*>(&Notify);
    m_screenVTable[3] = reinterpret_cast<void*>(&Refresh);
    m_screenVTable[4] = reinterpret_cast<void*>(&Setup);
    m_client = &client;
    m_categories = categories;
    s_active = this;
    // Main hook is published last: no category can open a partially installed shop.
    if (!m_cartSetup.Attach(abi::CartSetup, reinterpret_cast<void*>(&SetupCart),
            abi::CartSetupSignature, sizeof(abi::CartSetupSignature)) ||
        !m_cartFactory.Attach(abi::CartFactory, reinterpret_cast<void*>(&CreateCart),
            abi::CartFactorySignature, sizeof(abi::CartFactorySignature)) ||
        !m_performanceFactory.Attach(abi::PerformanceFactory, reinterpret_cast<void*>(&CreatePerformance),
            abi::PerformanceFactorySignature, sizeof(abi::PerformanceFactorySignature)) ||
        !m_setup.Attach(abi::SubSetup, reinterpret_cast<void*>(&Setup), abi::SetupSignature, sizeof(abi::SetupSignature)) ||
        !m_main.Attach(abi::MainCategories, reinterpret_cast<void*>(&MainCategories), abi::MainSignature, sizeof(abi::MainSignature)))
    {
        m_main.Restore(); m_setup.Restore(); m_performanceFactory.Restore();
        m_cartFactory.Restore(); m_cartSetup.Restore();
        m_client = nullptr;
        s_active = nullptr;
        return false;
    }
    return true;
}

bool CShop::AddOption(void* screen, std::uint32_t label, std::uint32_t id, std::uint32_t icon)
{
    const auto* name = Package(screen);
    if (!name) return false;
    const auto package = nfs::FEngManager::Get().FindPackage(name);
    const auto index = mw05::GetField<std::uint32_t>(screen, mw05::layout::IconScrollerNextOptionIndex);
    if (!package.IsValid() || index < 1 || index > 32) return false;
    using Hash = std::uint32_t(NFSMOD_CDECL*)(const char*);
    const auto hash = GameMemory::GetRebasedFunction<Hash>(mw05::address::function::FEHashUpper);
    char objectName[32]{};
    std::snprintf(objectName, sizeof(objectName), "option_%u", index);
    const auto target = hash(objectName);
    if (!package.FindObject(target).IsValid())
    {
        nfs::FEObject source(nullptr);
        for (auto previous = index; previous > 1 && !source.IsValid();)
        {
            std::snprintf(objectName, sizeof(objectName), "option_%u", --previous);
            source = package.FindObject(hash(objectName));
        }
        if (!source.IsValid() || !package.CloneObjectAfter(source, target)) return false;
    }
    using Allocate = void*(NFSMOD_CDECL*)(std::size_t);
    using Construct = void*(NFSMOD_THISCALL*)(void*, std::uint32_t, std::uint32_t, std::uint32_t);
    void* option = GameMemory::GetRebasedFunction<Allocate>(abi::Allocate)(0x58);
    if (!option) return false;
    GameMemory::GetRebasedFunction<Construct>(abi::OptionConstructor)(option, icon, label, 0);
    *static_cast<void***>(option) = m_optionVTable.data();
    mw05::GetField<const char*>(option, 0x4C) = CategoryPackage;
    mw05::GetField<std::uint32_t>(option, 0x50) = id;
    mw05::GetField<std::uint32_t>(option, 0x54) = 1;
    // 0x573960 takes native ownership. Do not release after insertion.
    const auto bound = nfs::IconScroller(static_cast<native::IconScroller*>(screen)).AddOption(
        nfs::IconOption(static_cast<native::IconOption*>(option)));
    return bound.IsValid();
}

void CShop::OpenCategory(const char* package, std::uint32_t category)
{
    auto* manager = nfs::FEngManager::Get().GetNativeObject();
    using Push = void(NFSMOD_THISCALL*)(void*, const char*, std::uint32_t, std::uint32_t, std::uint32_t);
    if (manager) GameMemory::GetRebasedFunction<Push>(abi::PushPackage)(manager, package, category, 0, 0);
}

void* NFSMOD_CDECL CShop::CreatePerformance(void* data)
{
    using Factory = void*(NFSMOD_CDECL*)(void*);
    // Reuse the performance resource, but never construct its engine-upgrade
    // controller for the registered category. All ordinary performance categories retain
    // their original factory and object layout.
    if (GameMemory::IsReadable(data, 12) &&
        (mw05::GetField<std::uint32_t>(data, 8) & 0xFFFFu) == s_active->m_categories.performance)
        return GameMemory::GetRebasedFunction<Factory>(abi::CategoryFactory)(data);
    return reinterpret_cast<Factory>(s_active->m_performanceFactory.trampoline)(data);
}

void CShop::CaptureCategory(void* screen)
{
    // Capture once even if Setup is called again on the same native instance.
    const auto inserted = m_categoryVisibility.emplace(screen, std::array<bool, 5>{});
    if (!inserted.second) return;
    auto& visibility = inserted.first->second;
    const auto package = FEngManager::Get().FindPackage(Package(screen));
    for (std::size_t i = 0; i < visibility.size(); ++i)
    {
        const auto object = package.FindObject(abi::StockOnlyObjects[i]);
        visibility[i] = object.IsValid() &&
            !(mw05::GetField<std::uint32_t>(object.GetNativeObject(), mw05::layout::FEObjectFlags) & mw05::layout::FEObjectHidden);
    }
}

void CShop::RestoreCategory(void* screen)
{
    const auto found = m_categoryVisibility.find(screen);
    if (found == m_categoryVisibility.end()) return;
    if (Package(screen))
    {
        const CFEngPackage package(Package(screen));
        for (std::size_t i = 0; i < found->second.size(); ++i)
            package.SetObjectVisible(abi::StockOnlyObjects[i], found->second[i]);
        using SetLanguage = void(NFSMOD_CDECL*)(const char*, std::uint32_t, std::uint32_t);
        GameMemory::GetRebasedFunction<SetLanguage>(mw05::address::function::FEngSetLanguageHash)(
            Package(screen), abi::DetailsTitle, abi::StockDetailsTitle);
    }
    m_categoryVisibility.erase(found);
}

void CShop::CaptureCart(void* screen)
{
    auto& nodes = m_cartNodes[screen];
    const nfs::CFEngPackage package(Package(screen));
    const auto view = nfs::FEngManager::Get().FindPackage(Package(screen));
    const auto remember = [&](std::uint32_t hash)
    {
        const auto node = view.FindObject(hash);
        if (!node.IsValid()) return;
        CartNode saved{};
        saved.hash = hash;
        saved.visible = !(mw05::GetField<std::uint32_t>(node.GetNativeObject(), mw05::layout::FEObjectFlags) & mw05::layout::FEObjectHidden);
        if (package.GetObjectTransform(hash, saved.x, saved.y, saved.scaleX, saved.scaleY))
        {
            // Text render-state X is its justification anchor. Keep it for the
            // right-aligned numeric columns, but restore via the actual centre
            // expected by SetObjectTransform (which calls FEngSetObjectCenter).
            saved.anchorX = saved.x;
            using Get = void(NFSMOD_CDECL*)(void*, float*, float*);
            GameMemory::GetRebasedFunction<Get>(mw05::address::function::FEngGetObjectCenter)(
                node.GetNativeObject(), &saved.x, &saved.y);
            nodes.push_back(saved);
        }
    };
    using Hash = std::uint32_t(NFSMOD_CDECL*)(const char*);
    const auto hash = GameMemory::GetRebasedFunction<Hash>(mw05::address::function::FEHashUpper);
    for (unsigned i = 1; i <= abi::CartRowCount; ++i)
        for (const auto* prefix : {"PART_NAME_", "PRICE_", "TRADE_IN_", "CHECK_ICON_", "OPTION_BACKING_"})
        {
            char name[40]{};
            std::snprintf(name, sizeof(name), "%s%u", prefix, i);
            remember(hash(name));
        }
    for (const auto id : {abi::CartRows, abi::CartHeat, abi::CartRemoveGroup}) remember(id);
}

void CShop::PresentCart(void* screen, const std::vector<ShopCartItem>& items, std::size_t selected, std::uint32_t cash)
{
    const auto found = m_cartNodes.find(screen);
    if (found == m_cartNodes.end() || !Package(screen)) return;
    const nfs::CFEngPackage package(Package(screen));
    for (const auto& node : found->second) SetCartVisibility(Package(screen), node.hash, false);
    SetCartVisibility(Package(screen), abi::CartRows, true);
    SetCartVisibility(Package(screen), abi::CartRemoveGroup, !items.empty());
    if (selected >= items.size()) selected = 0;
    using SetLanguage = void(NFSMOD_CDECL*)(const char*, std::uint32_t, std::uint32_t);
    GameMemory::GetRebasedFunction<SetLanguage>(mw05::address::function::FEngSetLanguageHash)(
        Package(screen), abi::CartRemoveText, items.empty() || items[selected].checked ? abi::CartRemoveLabel : abi::CartAddLabel);
    const auto number = [&](std::uint32_t id, long long value)
    {
        char text[40]{};
        std::snprintf(text, sizeof(text), "%lld", value);
        package.SetLiteralTextNode(id, text);
    };
    std::uint64_t cost = 0, trade = 0;
    for (const auto& item : items)
        if (item.checked) { cost += item.price; trade += item.tradeIn; }
    const auto total = static_cast<long long>(cost) - static_cast<long long>(trade);
    number(abi::CartCost, cost);
    number(abi::CartTradeIn, trade);
    number(abi::CartTotal, total);
    number(abi::CartCash, static_cast<long long>(cash) - total);

    // Reuse a bounded viewport of authored rows; selection scrolls the logical
    // list, so catalogs larger than the resource's row count still fit the panel.
    constexpr std::size_t VisibleRows = 6;
    constexpr float RowSpacing = 28.0f;
    const auto first = selected < VisibleRows ? 0 : selected - VisibleRows + 1;
    const auto end = std::min(items.size(), first + VisibleRows);
    const auto x = mw05::GetField<float>(screen, abi::ListOriginX);
    const auto originY = mw05::GetField<float>(screen, abi::ListOriginY);
    for (auto index = first; index < end; ++index)
    {
        const auto row = index - first;
        const auto hash = [row](const char* prefix)
        {
            char name[40]{};
            std::snprintf(name, sizeof(name), "%s%u", prefix, static_cast<unsigned>(row + 1));
            return StringHash::Calculate(name);
        };
        const auto name = hash("PART_NAME_"), price = hash("PRICE_"), tradeIn = hash("TRADE_IN_");
        const auto check = hash("CHECK_ICON_"), backing = hash("OPTION_BACKING_");
        const auto& item = items[index];
        // Assign strings before measuring their widths.
        package.SetLiteralTextNode(name, item.name.c_str());
        number(price, item.price);
        number(tradeIn, item.tradeIn);
        const auto y = originY + RowSpacing * static_cast<float>(row);
        SetCartPosition(Package(screen), name, x + 36.0f, y);
        SetCartPosition(Package(screen), check, x, y - 4.0f);
        SetCartPosition(Package(screen), backing, x + 276.0f, y + 10.0f);
        for (const auto& node : found->second)
            if (node.hash == price || node.hash == tradeIn)
                SetCartPosition(Package(screen), node.hash, node.anchorX, y, true);
        for (const auto id : {name, price, tradeIn, check}) SetCartVisibility(Package(screen), id, true);
        SetCartVisibility(Package(screen), backing, index == selected);
        package.AnimateObject(check, item.checked ? abi::CartChecked : abi::CartUnchecked, false);
    }
}

const char* CShop::GetPackageName(void* screen)
{
    return FrontendScreen(static_cast<native::FrontendScreen*>(screen)).GetPackageName();
}

bool CShop::ReadSelectedCarKey(std::uint32_t& key)
{
    auto* manager = reinterpret_cast<void*>(GameMemory::Rebase(abi::Manager));
    if (!GameMemory::IsReadable(manager, 8)) return false;
    const CarRecord car(mw05::GetField<native::FECarRecord*>(manager, 4));
    if (!car.CanReadKey()) return false;
    key = car.GetKey();
    return true;
}

std::uint32_t CShop::GetOptionId(void* option)
{
    return mw05::GetField<std::uint32_t>(option, 0x50);
}

void CShop::SetParent(void* screen, const char* package, std::uint32_t category)
{
    // Category screens reconstruct their parent after the exit animation.
    mw05::GetField<const char*>(screen, abi::ParentPackage) = package;
    mw05::GetField<std::uint32_t>(screen, abi::ParentCategory) = category;
}

void CShop::FinalizeOptions(void* screen)
{
    auto* controller = static_cast<std::uint8_t*>(screen) + 0x2C;
    using Finalize = void(NFSMOD_THISCALL*)(void*, std::uint32_t);
    const auto finalize = GameMemory::GetExecutableVirtualFunction<Finalize>(controller, 16);
    if (finalize) finalize(controller, 0);
}

void CShop::RefreshCategory(void* screen)
{
    GameMemory::GetRebasedFunction<ScreenMethod>(abi::BaseRefresh)(screen);
}

void CShop::NotifyCategory(void* screen, std::uint32_t message, void* object, std::uint32_t p1, std::uint32_t p2)
{
    GameMemory::GetRebasedFunction<NotifyMethod>(abi::CategoryNotify)(screen, message, object, p1, p2);
}

void CShop::NotifyBase(void* screen, std::uint32_t message, void* object, std::uint32_t p1, std::uint32_t p2)
{
    GameMemory::GetRebasedFunction<NotifyMethod>(abi::BaseNotify)(screen, message, object, p1, p2);
}

void CShop::OpenCart()
{
    auto* manager = FEngManager::Get().GetNativeObject();
    using Queue = void(NFSMOD_THISCALL*)(void*, const char*, std::uint32_t, std::uint32_t, std::uint32_t);
    if (manager) GameMemory::GetRebasedFunction<Queue>(abi::QueuePackage)(manager, abi::CartPackage, m_categories.cart, 0, 0);
}

void CShop::CloseCart()
{
    auto* manager = FEngManager::Get().GetNativeObject();
    using Pop = void(NFSMOD_THISCALL*)(void*, int);
    if (manager) GameMemory::GetRebasedFunction<Pop>(abi::PopPackage)(manager, 1);
}

void NFSMOD_FASTCALL CShop::MainCategories(void* screen, void*)
{
    auto& self = *s_active;
    reinterpret_cast<ScreenMethod>(self.m_main.trampoline)(screen);
    self.m_client->OnMainCategories(screen);
    // Native caller finalizes the complete list after this callback.
}

void NFSMOD_FASTCALL CShop::Setup(void* screen, void*)
{
    auto& self = *s_active;
    const auto category = mw05::GetField<std::uint32_t>(screen, 0x150);
    if (category != self.m_categories.category && category != self.m_categories.performance)
    {
        reinterpret_cast<ScreenMethod>(self.m_setup.trampoline)(screen);
        return;
    }
    if (category == self.m_categories.performance) self.CaptureCategory(screen);
    *static_cast<void***>(screen) = self.m_screenVTable.data();
    self.m_client->OnSetup(screen, category);
}

void NFSMOD_FASTCALL CShop::Refresh(void* screen, void*)
{
    s_active->m_client->OnRefresh(screen);
}

void NFSMOD_FASTCALL CShop::Notify(void* screen, void*, std::uint32_t message, void* object, std::uint32_t p1, std::uint32_t p2)
{
    s_active->m_client->OnNotify(screen, message, object, p1, p2);
}

void* NFSMOD_FASTCALL CShop::Destroy(void* screen, void*, std::uint32_t flags)
{
    s_active->RestoreCategory(screen);
    s_active->m_client->OnDestroy(screen);
    using Destructor = void*(NFSMOD_THISCALL*)(void*, std::uint32_t);
    return GameMemory::GetRebasedFunction<Destructor>(abi::SubDestructor)(screen, flags);
}

std::uint32_t NFSMOD_FASTCALL CShop::React(void* option, void*, const char*, std::uint32_t message, void*, std::uint32_t, std::uint32_t)
{
    // Native scroller dispatches this after ExitComplete.
    if (message == mw05::feng_message::ButtonPressed) s_active->m_client->OnReact(GetOptionId(option));
    return 0;
}

void* NFSMOD_CDECL CShop::CreateCart(void* data)
{
    auto& self = *s_active;
    using Factory = void*(NFSMOD_CDECL*)(void*);
    const bool custom = GameMemory::IsReadable(data, 12) &&
        mw05::GetField<std::uint32_t>(data, 8) == self.m_categories.cart;
    if (!custom) return reinterpret_cast<Factory>(self.m_cartFactory.trampoline)(data);
    if (!self.m_client->CanCreateCart())
    {
        self.m_client->OnCartCreated(false);
        return nullptr;
    }
    // Native constructor calls SetupCart synchronously. Never populate the
    // stock parts list for an extension's cart, or alter ordinary native carts.
    self.m_constructingCart = true;
    auto* result = reinterpret_cast<Factory>(self.m_cartFactory.trampoline)(data);
    self.m_constructingCart = false;
    self.m_client->OnCartCreated(result != nullptr);
    return result;
}

void NFSMOD_FASTCALL CShop::SetupCart(void* screen, void*)
{
    auto& self = *s_active;
    if (!self.m_constructingCart)
    {
        reinterpret_cast<ScreenMethod>(self.m_cartSetup.trampoline)(screen);
        return;
    }
    self.CaptureCart(screen);
    *static_cast<void***>(screen) = self.m_cartVTable.data();
    self.m_client->OnSetupCart(screen);
}

void NFSMOD_FASTCALL CShop::RefreshCart(void* screen, void*)
{
    s_active->m_client->OnRefreshCart(screen);
}

void NFSMOD_FASTCALL CShop::NotifyCart(void* screen, void*, std::uint32_t message, void*, std::uint32_t, std::uint32_t)
{
    s_active->m_client->OnNotifyCart(screen, message);
}

void CShop::RestoreCart(void* screen)
{
    const auto found = m_cartNodes.find(screen);
    if (found == m_cartNodes.end()) return;
    const CFEngPackage package(Package(screen));
    for (const auto& node : found->second)
    {
        package.SetObjectTransform(node.hash, node.x, node.y, node.scaleX, node.scaleY);
        SetCartVisibility(Package(screen), node.hash, node.visible);
    }
    m_cartNodes.erase(found);
}

void* NFSMOD_FASTCALL CShop::DestroyCart(void* screen, void*, std::uint32_t flags)
{
    auto& self = *s_active;
    self.RestoreCart(screen);
    self.m_client->OnDestroyCart(screen);
    using Destructor = void*(NFSMOD_THISCALL*)(void*, std::uint32_t);
    return GameMemory::GetRebasedFunction<Destructor>(abi::CartDestructor)(screen, flags);
}
} // namespace cpa::nfs
