#include "weapon/equipment_shop.hpp"
#include "game/game.hpp"
#include "platform/mw05/equipment.hpp"
#include "platform/mw05/native.hpp"
#include "ui/controls/icon_scroller.hpp"
#include "ui/feng/feng_manager.hpp"
#include "ui/feng/frontend_screen.hpp"
#include <cstdio>
#include <cwchar>
#include <cstring>

namespace cpa
{
namespace
{
namespace abi = game::mw05::equipment;
const char* Package(void* screen)
{
    return nfs::FrontendScreenView(static_cast<native::FrontendScreen*>(screen)).GetPackageName();
}
using ScreenMethod = void(CPA_THISCALL*)(void*);
using NotifyMethod = void(CPA_THISCALL*)(void*, std::uint32_t, void*, std::uint32_t, std::uint32_t);
constexpr const char* CategoryPackage = "CustomizeCategory.fng";
constexpr const char* TierPackage = "CustomizePerformance.fng";
}

bool CEquipmentShop::Install()
{
    if (m_installed) return true;
    if (!g_pGame->pCareer->GetPoliceCareerProfile().IsInstalled() || !g_pGame->pCareer->pGarage->IsReady() ||
        !nfs::SpikeStrip::IsAvailable() ||
        !GameMemory::MatchesCode(abi::PerformanceFactory, abi::PerformanceFactorySignature) ||
        !GameMemory::MatchesCode(abi::CategoryFactory, abi::CategoryFactorySignature) ||
        !GameMemory::MatchesCode(abi::MainCategories, abi::MainSignature) ||
        !GameMemory::MatchesCode(abi::SubSetup, abi::SetupSignature) ||
        !GameMemory::MatchesCode(abi::RemoveCar, abi::RemoveSignature) ||
        !GameMemory::MatchesCode(abi::OptionConstructor, abi::OptionSignature) ||
        !GameMemory::MatchesCode(abi::CategoryNotify, abi::CategoryNotifySignature) ||
        !GameMemory::MatchesCode(abi::DebitCash, abi::DebitSignature)) return false;
    const auto* options = reinterpret_cast<const std::uintptr_t*>(GameMemory::Rebase(abi::OptionVTable));
    const auto* screens = reinterpret_cast<const std::uintptr_t*>(GameMemory::Rebase(abi::SubVTable));
    constexpr std::uintptr_t expectedOptions[] = {0x7B4260, 0x7AA020, 0x7AA050};
    constexpr std::uintptr_t expectedScreens[] = {0x7C2A00, 0x7BB870, 0x573810, 0x7B1070, 0x7BFBD0};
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
    m_optionVTable[1] = reinterpret_cast<void*>(&React);
    m_screenVTable[0] = reinterpret_cast<void*>(&Destroy);
    m_screenVTable[1] = reinterpret_cast<void*>(&Notify);
    m_screenVTable[3] = reinterpret_cast<void*>(&Refresh);
    m_screenVTable[4] = reinterpret_cast<void*>(&Setup);
    auto& language = *g_pGame->pUI->pLanguage;
    if (!language.AddTextSource(&Text, this)) return false;
    // Main hook is published last: no category can open a partially installed shop.
    if (!m_performanceFactory.Attach(abi::PerformanceFactory, reinterpret_cast<void*>(&CreatePerformance),
            abi::PerformanceFactorySignature, sizeof(abi::PerformanceFactorySignature)) ||
        !m_remove.Attach(abi::RemoveCar, reinterpret_cast<void*>(&RemoveCar), abi::RemoveSignature, sizeof(abi::RemoveSignature)) ||
        !m_setup.Attach(abi::SubSetup, reinterpret_cast<void*>(&Setup), abi::SetupSignature, sizeof(abi::SetupSignature)) ||
        !m_main.Attach(abi::MainCategories, reinterpret_cast<void*>(&MainCategories), abi::MainSignature, sizeof(abi::MainSignature)))
    {
        m_main.Restore(); m_setup.Restore(); m_remove.Restore(); m_performanceFactory.Restore();
        language.RemoveTextSource(this);
        return false;
    }
    m_installed = true;
    return true;
}

std::string CEquipmentShop::Encode(const char* english, const wchar_t* russian) const
{
    char buffer[1024]{};
    if (g_pGame->pUI->pLanguage->IsLanguage(game::frontend_language::Russian) &&
        g_pGame->pUI->pLanguage->EncodeText(russian, buffer, sizeof(buffer))) return buffer;
    return english;
}

bool CEquipmentShop::Text(void* owner, std::uint32_t hash, const char*& result)
{
    const auto index = hash - abi::LabelBase;
    if (index >= 5) return false;
    static const char* en[] = {"Equipment", "Spike strip", "Pro", "Super Pro", "Ultimate"};
    static const wchar_t* ru[] = {L"Оснащение", L"Полоса с шипами", L"Про", L"Супер Про", L"Ультимативный"};
    auto& self = *static_cast<CEquipmentShop*>(owner);
    const auto value = self.Encode(en[index], ru[index]);
    auto& buffer = self.m_labels[index];
    std::snprintf(buffer.data(), buffer.size(), "%s", value.c_str());
    result = buffer.data();
    return true;
}

bool CEquipmentShop::CaptureSelected(EquipmentCar& car)
{
    auto* manager = reinterpret_cast<void*>(GameMemory::Rebase(abi::Manager));
    if (!GameMemory::IsReadable(manager, 8) || !g_pGame->pCareer->HasActivePoliceCareer()) return false;
    auto* record = game::GetField<native::FECarRecord*>(manager, 4);
    const nfs::CarRecordView view(record);
    return view.CanReadKey() && g_pGame->pEquipmentProfile->Capture(view.GetKey(), car);
}

bool CEquipmentShop::MatchesSelected(const EquipmentCar& car)
{
    EquipmentCar current{};
    return CaptureSelected(current) && current.profileRevision == car.profileRevision &&
        current.car.key == car.car.key && g_pGame->pEquipmentProfile->IsCurrent(car);
}

bool CEquipmentShop::AddOption(void* screen, std::uint32_t label, std::uint32_t id, std::uint32_t icon)
{
    const auto* name = Package(screen);
    if (!name) return false;
    const auto package = nfs::FEngManagerView::Get().FindPackage(name);
    const auto index = game::GetField<std::uint32_t>(screen, game::layout::IconScrollerNextOptionIndex);
    if (!package.IsValid() || index < 1 || index > 32) return false;
    using Hash = std::uint32_t(CPA_CDECL*)(const char*);
    const auto hash = GameMemory::GetRebasedFunction<Hash>(game::address::function::FEHashUpper);
    char objectName[32]{};
    std::snprintf(objectName, sizeof(objectName), "option_%u", index);
    const auto target = hash(objectName);
    if (!package.FindObject(target).IsValid())
    {
        nfs::FEObjectView source(nullptr);
        for (auto previous = index; previous > 1 && !source.IsValid();)
        {
            std::snprintf(objectName, sizeof(objectName), "option_%u", --previous);
            source = package.FindObject(hash(objectName));
        }
        if (!source.IsValid() || !package.CloneObjectAfter(source, target)) return false;
    }
    using Allocate = void*(CPA_CDECL*)(std::size_t);
    using Construct = void*(CPA_THISCALL*)(void*, std::uint32_t, std::uint32_t, std::uint32_t);
    void* option = GameMemory::GetRebasedFunction<Allocate>(abi::Allocate)(0x58);
    if (!option) return false;
    GameMemory::GetRebasedFunction<Construct>(abi::OptionConstructor)(option, icon, label, 0);
    *static_cast<void***>(option) = m_optionVTable.data();
    game::GetField<const char*>(option, 0x4C) = CategoryPackage;
    game::GetField<std::uint32_t>(option, 0x50) = id;
    game::GetField<std::uint32_t>(option, 0x54) = 1;
    // 0x573960 takes native ownership. Do not release after insertion.
    const auto bound = nfs::IconScrollerView(static_cast<native::IconScroller*>(screen)).AddOption(
        nfs::IconOptionView(static_cast<native::IconOption*>(option)));
    return bound.IsValid();
}

void CPA_FASTCALL CEquipmentShop::MainCategories(void* screen, void*)
{
    auto& self = *g_pGame->pEquipmentShop;
    reinterpret_cast<ScreenMethod>(self.m_main.trampoline)(screen);
    EquipmentCar car{};
    if (self.CaptureSelected(car)) self.AddOption(screen, abi::LabelBase, abi::Category, abi::EquipmentIcon);
    // Caller 0x7BFFF0 / 0x7BFC50 finalizes the complete list afterwards.
}

void CEquipmentShop::Open(const char* package, std::uint32_t category)
{
    auto* manager = nfs::FEngManagerView::Get().GetNativeObject();
    using Push = void(CPA_THISCALL*)(void*, const char*, std::uint32_t, std::uint32_t, std::uint32_t);
    if (manager) GameMemory::GetRebasedFunction<Push>(abi::PushPackage)(manager, package, category, 0, 0);
}

std::uint32_t CPA_FASTCALL CEquipmentShop::React(void* option, void*, const char*, std::uint32_t message, void*, std::uint32_t, std::uint32_t)
{
    // Called by the native scroller after ExitComplete, not during input dispatch.
    if (message == game::feng_message::ButtonPressed)
    {
        EquipmentCar car{};
        auto& self = *g_pGame->pEquipmentShop;
        if (self.CaptureSelected(car))
        {
            const auto id = game::GetField<std::uint32_t>(option, 0x50);
            if (id == abi::Category) self.Open(CategoryPackage, abi::Category);
            else if (id == abi::SpikeStrip) self.Open(TierPackage, abi::SpikeStrip);
        }
    }
    return 0;
}

void* CPA_CDECL CEquipmentShop::CreatePerformance(void* data)
{
    using Factory = void*(CPA_CDECL*)(void*);
    // Reuse the performance resource, but never construct its engine-upgrade
    // controller for our category. All ordinary performance categories retain
    // their original factory and object layout.
    if (GameMemory::IsReadable(data, 12) &&
        (game::GetField<std::uint32_t>(data, 8) & 0xFFFFu) == abi::SpikeStrip)
        return GameMemory::GetRebasedFunction<Factory>(abi::CategoryFactory)(data);
    return reinterpret_cast<Factory>(g_pGame->pEquipmentShop->m_performanceFactory.trampoline)(data);
}

WeaponTier CEquipmentShop::PendingTier(const EquipmentCar& car)
{
    if (m_cartTier != WeaponTier::None &&
        (m_cartCar.profileRevision != car.profileRevision || m_cartCar.car.key != car.car.key ||
         !g_pGame->pEquipmentProfile->IsCurrent(m_cartCar))) m_cartTier = WeaponTier::None;
    return m_cartTier;
}

void CPA_FASTCALL CEquipmentShop::Setup(void* screen, void*)
{
    auto& self = *g_pGame->pEquipmentShop;
    const auto category = game::GetField<std::uint32_t>(screen, 0x150);
    if (category != abi::Category && category != abi::SpikeStrip)
    {
        reinterpret_cast<ScreenMethod>(self.m_setup.trampoline)(screen);
        return;
    }
    // Avoid duplicate native ownership if Setup is requested again on this instance.
    if (self.m_screens.find(screen) != self.m_screens.end()) { self.Present(screen); return; }
    Screen state{};
    state.category = category;
    self.CaptureSelected(state.car);
    if (category == abi::SpikeStrip)
    {
        const auto package = nfs::FEngManagerView::Get().FindPackage(Package(screen));
        for (std::size_t i = 0; i < state.stockVisible.size(); ++i)
        {
            const auto object = package.FindObject(abi::StockOnlyObjects[i]);
            state.stockVisible[i] = object.IsValid() &&
                !(game::GetField<std::uint32_t>(object.GetNativeObject(), game::layout::FEObjectFlags) & game::layout::FEObjectHidden);
        }
    }
    self.m_screens.emplace(screen, state);
    *static_cast<void***>(screen) = self.m_screenVTable.data();
    // Customize screens recreate their parent after the exit animation. They
    // are not a package stack that can be unwound with PopPackage.
    game::GetField<const char*>(screen, abi::ParentPackage) =
        category == abi::Category ? "CustomizeMain.fng" : CategoryPackage;
    game::GetField<std::uint32_t>(screen, abi::ParentCategory) =
        category == abi::Category ? 0 : abi::Category;
    bool populated = false;
    if (category == abi::Category)
        populated = self.AddOption(screen, abi::LabelBase + 1, abi::SpikeStrip, abi::EquipmentIcon);
    else
        for (std::uint32_t tier = 1; tier <= 3; ++tier)
            populated = self.AddOption(screen, abi::LabelBase + 1 + tier, tier, abi::UpgradeIcon) || populated;
    // Same controller finalization as stock SetupParts/SetupPerformance.
    auto* controller = static_cast<std::uint8_t*>(screen) + 0x2C;
    using Finalize = void(CPA_THISCALL*)(void*, std::uint32_t);
    const auto finalize = GameMemory::GetExecutableVirtualFunction<Finalize>(controller, 16);
    if (finalize && populated) finalize(controller, 0);
    self.Present(screen);
}

void CPA_FASTCALL CEquipmentShop::Refresh(void* screen, void*)
{
    g_pGame->pEquipmentShop->Present(screen);
}

void CEquipmentShop::Present(void* screen)
{
    const auto found = m_screens.find(screen);
    if (found == m_screens.end()) return;
    const auto* packageName = Package(screen);
    if (!packageName) return;
    const nfs::IconScrollerView carousel(static_cast<native::IconScroller*>(screen));
    if (!carousel.GetCurrentOption().IsValid()) return;
    GameMemory::GetRebasedFunction<ScreenMethod>(abi::BaseRefresh)(screen);
    const nfs::CFEngPackage package(packageName);
    const auto& state = found->second;
    const auto title = state.category == abi::Category ? Encode("Equipment", L"Оснащение") : Encode("Spike strip", L"Полоса с шипами");
    package.SetLiteralTextNode(abi::Title, title.c_str());
    // Remove stock backroom/heat/unlock hints. These do not describe weapons.
    for (const auto hash : {0xCFFB7033u, 0xD0582FEBu, 0x8805E665u}) package.SetObjectVisible(hash, false);
    // This is the price summary, not a heat/unlock hint.
    package.SetObjectVisible(abi::MoneyPanel, true);
    std::uint32_t cash = 0;
    g_pGame->pEquipmentProfile->ReadCash(cash);
    char amount[32]{};
    std::snprintf(amount, sizeof(amount), "%lu", static_cast<unsigned long>(cash));
    package.SetLiteralTextNode(abi::CashText, amount);
    for (const auto hash : {abi::TradeInText, abi::CostText, abi::TotalText}) package.SetLiteralTextNode(hash, "0");
    if (state.category != abi::SpikeStrip)
    {
        const auto pending = PendingTier(state.car);
        const bool installed = g_pGame->pEquipmentProfile->GetTier(state.car) != WeaponTier::None;
        package.SetObjectVisible(abi::StatusIcon, pending != WeaponTier::None || installed);
        if (pending != WeaponTier::None || installed)
            package.SetTextureNode(abi::StatusIcon, pending != WeaponTier::None ? abi::CartTexture : abi::InstalledTexture);
        return;
    }
    const auto id = game::GetField<std::uint32_t>(carousel.GetCurrentOption().GetNativeObject(), 0x50);
    if (id < 1 || id > 3) return;
    const auto tier = static_cast<WeaponTier>(id);
    const auto installed = g_pGame->pEquipmentProfile->GetTier(state.car);
    const auto& spec = GetSpikeStripTier(tier);
    const auto& old = GetSpikeStripTier(installed);
    std::snprintf(amount, sizeof(amount), "%u", tier > installed ? old.price : 0);
    package.SetLiteralTextNode(abi::TradeInText, amount);
    std::snprintf(amount, sizeof(amount), "%u", tier > installed ? spec.price : 0);
    package.SetLiteralTextNode(abi::CostText, amount);
    const auto pending = PendingTier(state.car);
    const bool inCart = pending == tier;
    const bool isInstalled = installed == tier;
    package.SetObjectVisible(abi::StatusIcon, inCart || isInstalled);
    if (inCart || isInstalled)
        package.SetTextureNode(abi::StatusIcon, inCart ? abi::CartTexture : abi::InstalledTexture);
    std::snprintf(amount, sizeof(amount), "%u", id);
    package.SetLiteralTextNode(abi::CurrentLevelText, amount);
    package.SetLiteralTextNode(abi::LevelCountText, "3");

    // These nodes are authored in CustomizePerformance. GenericTop has neither
    // this panel nor its money nodes. Its primary label is a GROUP, not FEText,
    // so cloning it through CFEText previously produced no characteristic rows.
    package.SetObjectVisible(abi::Details, true);
    for (const auto hash : abi::StockOnlyObjects) package.SetObjectVisible(hash, false);
    package.SetLiteralTextNode(abi::DetailsTitle, Encode("Equipment details", L"Характеристики оснащения").c_str());
    char en[256]{}; wchar_t ru[256]{};
    std::snprintf(en, sizeof(en), "Uses: %u -> %u", old.uses, spec.uses);
    std::swprintf(ru, 256, L"Использования: %u → %u", old.uses, spec.uses);
    package.SetLiteralTextNode(abi::DetailsRows[0], Encode(en, ru).c_str());
    std::snprintf(en, sizeof(en), "Cooldown: %u -> %u s", old.cooldownMs / 1000, spec.cooldownMs / 1000);
    std::swprintf(ru, 256, L"Перезарядка: %u → %u с", old.cooldownMs / 1000, spec.cooldownMs / 1000);
    package.SetLiteralTextNode(abi::DetailsRows[1], Encode(en, ru).c_str());
    package.SetLiteralTextNode(abi::DetailsRows[2], inCart
        ? Encode("In cart. Select again to remove.", L"В корзине. Выберите повторно для удаления.").c_str()
        : isInstalled ? Encode("Installed", L"Установлено").c_str()
        : Encode("Add to Cart, then View Cart to purchase.", L"Добавьте в корзину и откройте её для покупки.").c_str());
    const auto total = pending > installed ? GetSpikeStripTier(pending).price - old.price : 0;
    std::snprintf(amount, sizeof(amount), "%u", total);
    package.SetLiteralTextNode(abi::TotalText, amount);
}

void CEquipmentShop::Notice(void* screen, const char* english, const wchar_t* russian)
{
    const auto found = m_screens.find(screen);
    const auto* package = Package(screen);
    if (found == m_screens.end() || !package) return;
    nfs::OkDialog dialog;
    dialog.id = "equipment_notice"; dialog.ownerPackage = package; dialog.text = Encode(english, russian);
    const auto clear = [this, screen]() { auto i = m_screens.find(screen); if (i != m_screens.end()) i->second.modal = false; };
    dialog.onOk = [clear](void*) { clear(); };
    dialog.onDismiss = dialog.onOk; dialog.onInvalidated = clear;
    found->second.modal = true;
    if (!g_pGame->pUI->pDialogs->ShowOk(dialog).IsAccepted()) clear();
}

void CEquipmentShop::Activate(void* screen)
{
    auto found = m_screens.find(screen);
    if (found == m_screens.end() || found->second.modal || found->second.transitioning || !Package(screen)) return;
    const auto context = found->second.car;
    if (!MatchesSelected(context))
    {
        Notice(screen, "Car or profile changed. Reopen Equipment.", L"Машина или профиль изменились. Откройте оснащение заново.");
        return;
    }
    if (found->second.category == abi::Category)
    {
        const auto option = nfs::IconScrollerView(static_cast<native::IconScroller*>(screen)).GetCurrentOption();
        found->second.transitioning = true;
        GameMemory::GetRebasedFunction<NotifyMethod>(abi::BaseNotify)(
            screen, game::feng_message::ButtonPressed, option.GetBoundObject().GetNativeObject(), 0, 0);
        return;
    }
    const auto option = nfs::IconScrollerView(static_cast<native::IconScroller*>(screen)).GetCurrentOption();
    if (!option.IsValid()) return;
    const auto id = game::GetField<std::uint32_t>(option.GetNativeObject(), 0x50);
    if (id < 1 || id > 3) return;
    const auto tier = static_cast<WeaponTier>(id);
    const auto previous = g_pGame->pEquipmentProfile->GetTier(context);
    if (tier <= previous) { Notice(screen, "This level is already owned.", L"Этот уровень уже куплен."); return; }
    m_cartTier = PendingTier(context) == tier ? WeaponTier::None : tier;
    m_cartCar = context;
    Present(screen);
}

void CEquipmentShop::Checkout(void* screen)
{
    const auto found = m_screens.find(screen);
    if (found == m_screens.end() || found->second.modal || found->second.transitioning) return;
    const auto context = found->second.car;
    if (!MatchesSelected(context)) return;
    const auto tier = PendingTier(context);
    const auto previous = g_pGame->pEquipmentProfile->GetTier(context);
    if (tier == WeaponTier::None || tier <= previous)
    {
        m_cartTier = WeaponTier::None;
        Notice(screen, "Equipment cart is empty.", L"Корзина оснащения пуста.");
        return;
    }
    const auto id = static_cast<unsigned>(tier);
    const auto cost = GetSpikeStripTier(tier).price - GetSpikeStripTier(previous).price;
    char en[256]{}; wchar_t ru[256]{};
    std::snprintf(en, sizeof(en), "Buy and install spike strip level %u for %u? Equipment is saved with your game.", id, cost);
    std::swprintf(ru, 256, L"Купить и установить шипы уровня %u за %u? Оснащение сохраняется вместе с игрой.", id, cost);
    nfs::YesNoDialog dialog;
    dialog.id = "buy_equipment"; dialog.ownerPackage = Package(screen); dialog.text = Encode(en, ru);
    const auto clear = [this, screen]() { auto i = m_screens.find(screen); if (i != m_screens.end()) i->second.modal = false; };
    dialog.onNo = [clear](void*) { clear(); };
    dialog.onDismiss = dialog.onNo; dialog.onInvalidated = clear;
    dialog.onYes = [this, context, tier, previous, screen, clear](void* sender)
    {
        clear();
        if (sender != screen || m_screens.find(screen) == m_screens.end() || !MatchesSelected(context) ||
            g_pGame->pEquipmentProfile->GetTier(context) != previous || PendingTier(context) != tier) return;
        const auto result = g_pGame->pEquipmentProfile->Purchase(context, tier);
        if (result == EquipmentPurchase::Purchased || result == EquipmentPurchase::AlreadyOwned) m_cartTier = WeaponTier::None;
        Present(screen);
        if (result == EquipmentPurchase::InsufficientCash) Notice(screen, "Not enough cash.", L"Недостаточно денег.");
        else if (result == EquipmentPurchase::Unavailable) Notice(screen, "Purchase unavailable.", L"Покупка недоступна.");
    };
    found->second.modal = true;
    if (!g_pGame->pUI->pDialogs->ShowYesNo(dialog).IsAccepted()) clear();
}

void CPA_FASTCALL CEquipmentShop::Notify(void* screen, void*, std::uint32_t message, void* object, std::uint32_t p1, std::uint32_t p2)
{
    auto& self = *g_pGame->pEquipmentShop;
    if (g_pGame->pUI->pDialogs->HandleResponse(Package(screen), screen, message)) return;
    const auto found = self.m_screens.find(screen);
    if (found == self.m_screens.end() || found->second.modal) return;
    if (message == game::feng_message::ExitComplete)
    {
        // Includes the parent's reconstruction on Back and the option's React
        // on forward navigation. BaseNotify alone omits the former.
        GameMemory::GetRebasedFunction<NotifyMethod>(abi::CategoryNotify)(screen, message, object, p1, p2);
        return;
    }
    if (message == abi::ViewCart || message == abi::ViewCartAlternate)
    {
        self.Checkout(screen);
        return;
    }
    const bool back = message == game::feng_message::PadBack;
    const bool accept = message == game::feng_message::PadAccept || message == game::feng_message::ButtonPressed;
    if (found->second.transitioning && (back || accept)) return;
    if (back || accept)
    {
        // FEng can deliver PAD_ACCEPT and BUTTON_PRESSED for the same press.
        const auto now = GetTickCount();
        if (found->second.hasInput && now - found->second.lastInput < 250) return;
        found->second.lastInput = now;
        found->second.hasInput = true;
    }
    if (back)
    {
        if (!nfs::IconScrollerView(static_cast<native::IconScroller*>(screen)).IsAcceptEnabled()) return;
        found->second.transitioning = true;
        GameMemory::GetRebasedFunction<NotifyMethod>(abi::CategoryNotify)(screen, message, object, p1, p2);
        return;
    }
    const nfs::IconScrollerView carousel(static_cast<native::IconScroller*>(screen));
    const auto option = carousel.GetCurrentOption();
    if (!option.IsValid()) return;
    if (accept)
    {
        if (carousel.IsAcceptEnabled() && option.CanActivate() &&
            (message == game::feng_message::PadAccept || option.GetBoundObject().GetNativeObject() == object))
            self.Activate(screen);
        return; // Never allow the native category/part purchase path.
    }
    GameMemory::GetRebasedFunction<NotifyMethod>(abi::BaseNotify)(screen, message, object, p1, p2);
}

void* CPA_FASTCALL CEquipmentShop::Destroy(void* screen, void*, std::uint32_t flags)
{
    auto& screens = g_pGame->pEquipmentShop->m_screens;
    const auto found = screens.find(screen);
    if (found != screens.end() && found->second.category == abi::SpikeStrip && Package(screen))
    {
        // Restore the shared resource before an ordinary engine screen uses it.
        const nfs::CFEngPackage package(Package(screen));
        for (std::size_t i = 0; i < found->second.stockVisible.size(); ++i)
            package.SetObjectVisible(abi::StockOnlyObjects[i], found->second.stockVisible[i]);
        using SetLanguage = void(CPA_CDECL*)(const char*, std::uint32_t, std::uint32_t);
        GameMemory::GetRebasedFunction<SetLanguage>(game::address::function::FEngSetLanguageHash)(
            Package(screen), abi::DetailsTitle, abi::StockDetailsTitle);
    }
    screens.erase(screen);
    using Destructor = void*(CPA_THISCALL*)(void*, std::uint32_t);
    return GameMemory::GetRebasedFunction<Destructor>(abi::SubDestructor)(screen, flags);
}

bool CPA_FASTCALL CEquipmentShop::RemoveCar(native::PlayerCarDatabase* cars, void*, std::uint32_t key, std::uint32_t flags, bool career)
{
    using Remove = bool(CPA_THISCALL*)(native::PlayerCarDatabase*, std::uint32_t, std::uint32_t, bool);
    const bool removed = reinterpret_cast<Remove>(g_pGame->pEquipmentShop->m_remove.trampoline)(cars, key, flags, career);
    if (removed) g_pGame->pEquipmentProfile->OnCarRemoved(cars, key);
    return removed;
}
} // namespace cpa
