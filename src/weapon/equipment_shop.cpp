#include "weapon/equipment_shop.hpp"
#include "game/game.hpp"
#include "platform/mw05/equipment.hpp"
#include "platform/mw05/shop.hpp"
#include "platform/mw05/native.hpp"
#include "ui/controls/icon_scroller.hpp"
#include "ui/feng/feng_manager.hpp"
#include <cstdio>
#include <cwchar>

namespace cpa
{
namespace
{
namespace abi = game::mw05::equipment;
namespace shop = game::mw05::shop;
const char* Package(void* screen)
{
    return nfs::CShop::GetPackageName(screen);
}
constexpr const char* CategoryPackage = "CustomizeCategory.fng";
constexpr const char* TierPackage = "CustomizePerformance.fng";
}

bool CEquipmentShop::Install()
{
    if (m_installed) return true;
    if (!g_pGame->pCareer->GetPoliceCareerProfile().IsInstalled() || !g_pGame->pCareer->pGarage->IsReady() ||
        !nfs::SpikeStrip::IsAvailable() ||
        !GameMemory::MatchesCode(abi::RemoveCar, abi::RemoveSignature) ||
        !GameMemory::MatchesCode(abi::DebitCash, abi::DebitSignature)) return false;
    auto& language = *g_pGame->pUI->pLanguage;
    if (!language.AddTextSource(&Text, this)) return false;
    // Register Equipment only after its profile invalidation hook is ready.
    if (!m_remove.Attach(abi::RemoveCar, reinterpret_cast<void*>(&RemoveCar), abi::RemoveSignature, sizeof(abi::RemoveSignature)) ||
        !m_shop.Install(*this, {abi::Category, abi::SpikeStrip, abi::CartCategory}))
    {
        m_remove.Restore();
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
    if (index >= 6) return false;
    static const char* en[] = {"Equipment", "Spike strip", "Pro", "Super Pro", "Ultimate", "No equipment"};
    static const wchar_t* ru[] = {L"Оснащение", L"Полоса с шипами", L"Про", L"Супер Про", L"Ультимативный", L"Без оснащения"};
    auto& self = *static_cast<CEquipmentShop*>(owner);
    const auto value = self.Encode(en[index], ru[index]);
    auto& buffer = self.m_labels[index];
    std::snprintf(buffer.data(), buffer.size(), "%s", value.c_str());
    result = buffer.data();
    return true;
}

bool CEquipmentShop::CaptureSelected(EquipmentCar& car)
{
    std::uint32_t key = 0;
    return g_pGame->pCareer->HasActivePoliceCareer() && nfs::CShop::ReadSelectedCarKey(key) &&
        g_pGame->pEquipmentProfile->Capture(key, car);
}

bool CEquipmentShop::MatchesSelected(const EquipmentCar& car)
{
    EquipmentCar current{};
    return CaptureSelected(current) && current.profileRevision == car.profileRevision &&
        current.car.key == car.car.key && g_pGame->pEquipmentProfile->IsCurrent(car);
}

void CEquipmentShop::OnMainCategories(void* screen)
{
    EquipmentCar car{};
    if (CaptureSelected(car)) m_shop.AddOption(screen, abi::LabelBase, abi::Category, abi::EquipmentIcon);
}

void CEquipmentShop::OnReact(std::uint32_t id)
{
    EquipmentCar car{};
    if (!CaptureSelected(car)) return;
    if (id == abi::Category) m_shop.OpenCategory(CategoryPackage, abi::Category);
    else if (id == abi::SpikeStrip) m_shop.OpenCategory(TierPackage, abi::SpikeStrip);
}

std::optional<WeaponTier> CEquipmentShop::PendingTier(const EquipmentCar& car)
{
    if (m_cartTier &&
        (m_cartCar.profileRevision != car.profileRevision || m_cartCar.car.key != car.car.key ||
         !g_pGame->pEquipmentProfile->IsCurrent(m_cartCar))) m_cartTier.reset();
    return m_cartTier;
}

void CEquipmentShop::OnSetup(void* screen, std::uint32_t category)
{
    // Avoid duplicate native ownership if Setup is requested again on this instance.
    if (m_screens.find(screen) != m_screens.end()) { Present(screen); return; }
    Screen state{};
    state.category = category;
    CaptureSelected(state.car);
    m_screens.emplace(screen, state);
    m_shop.SetParent(screen, category == abi::Category ? "CustomizeMain.fng" : CategoryPackage,
        category == abi::Category ? 0 : abi::Category);
    bool populated = false;
    if (category == abi::Category)
        populated = m_shop.AddOption(screen, abi::LabelBase + 1, abi::SpikeStrip, abi::EquipmentIcon);
    else
    {
        populated = m_shop.AddOption(screen, abi::LabelBase + 5, 0, abi::UpgradeIcon);
        for (std::uint32_t tier = 1; tier <= 3; ++tier)
            populated = m_shop.AddOption(screen, abi::LabelBase + 1 + tier, tier, abi::UpgradeIcon) || populated;
    }
    if (populated) m_shop.FinalizeOptions(screen);
    Present(screen);
}

void CEquipmentShop::OnRefresh(void* screen)
{
    Present(screen);
}

void CEquipmentShop::Present(void* screen)
{
    const auto found = m_screens.find(screen);
    if (found == m_screens.end()) return;
    const auto* packageName = Package(screen);
    if (!packageName) return;
    const nfs::IconScrollerView carousel(static_cast<native::IconScroller*>(screen));
    if (!carousel.GetCurrentOption().IsValid()) return;
    m_shop.RefreshCategory(screen);
    const nfs::CFEngPackage package(packageName);
    const auto& state = found->second;
    const auto title = state.category == abi::Category ? Encode("Equipment", L"Оснащение") : Encode("Spike strip", L"Полоса с шипами");
    package.SetLiteralTextNode(shop::Title, title.c_str());
    // Remove stock backroom/heat/unlock hints. These do not describe weapons.
    for (const auto hash : {0xCFFB7033u, 0xD0582FEBu, 0x8805E665u}) package.SetObjectVisible(hash, false);
    // This is the price summary, not a heat/unlock hint.
    package.SetObjectVisible(shop::MoneyPanel, true);
    std::uint32_t cash = 0;
    g_pGame->pEquipmentProfile->ReadCash(cash);
    char amount[32]{};
    std::snprintf(amount, sizeof(amount), "%lu", static_cast<unsigned long>(cash));
    package.SetLiteralTextNode(shop::CashText, amount);
    for (const auto hash : {shop::TradeInText, shop::CostText, shop::TotalText}) package.SetLiteralTextNode(hash, "0");
    if (state.category != abi::SpikeStrip)
    {
        const auto pending = PendingTier(state.car);
        const bool installed = g_pGame->pEquipmentProfile->GetTier(state.car) != WeaponTier::None;
        package.SetObjectVisible(shop::StatusIcon, pending.has_value() || installed);
        if (pending.has_value() || installed)
            package.SetTextureNode(shop::StatusIcon, pending.has_value() ? shop::CartTexture : shop::InstalledTexture);
        return;
    }
    const auto id = m_shop.GetOptionId(carousel.GetCurrentOption().GetNativeObject());
    if (id > 3) return;
    const auto tier = static_cast<WeaponTier>(id);
    const auto installed = g_pGame->pEquipmentProfile->GetTier(state.car);
    const auto& spec = GetSpikeStripTier(tier);
    const auto& old = GetSpikeStripTier(installed);
    std::snprintf(amount, sizeof(amount), "%u", tier > installed ? old.price : 0);
    package.SetLiteralTextNode(shop::TradeInText, amount);
    std::snprintf(amount, sizeof(amount), "%u", tier > installed ? spec.price : 0);
    package.SetLiteralTextNode(shop::CostText, amount);
    const auto pending = PendingTier(state.car);
    const bool inCart = pending && *pending == tier;
    const bool isInstalled = installed == tier;
    package.SetObjectVisible(shop::StatusIcon, inCart || isInstalled);
    if (inCart || isInstalled)
        package.SetTextureNode(shop::StatusIcon, inCart ? shop::CartTexture : shop::InstalledTexture);
    std::snprintf(amount, sizeof(amount), "%u", id);
    package.SetLiteralTextNode(shop::CurrentLevelText, amount);
    package.SetLiteralTextNode(shop::LevelCountText, "3");

    // These nodes are authored in CustomizePerformance. GenericTop has neither
    // this panel nor its money nodes. Its primary label is a GROUP, not FEText,
    // so cloning it through CFEText previously produced no characteristic rows.
    package.SetObjectVisible(shop::Details, true);
    for (const auto hash : shop::StockOnlyObjects) package.SetObjectVisible(hash, false);
    package.SetLiteralTextNode(shop::DetailsTitle, Encode("Equipment details", L"Характеристики оснащения").c_str());
    char en[256]{}; wchar_t ru[256]{};
    std::snprintf(en, sizeof(en), "Uses: %u -> %u", old.uses, spec.uses);
    std::swprintf(ru, 256, L"Использования: %u → %u", old.uses, spec.uses);
    package.SetLiteralTextNode(shop::DetailsRows[0], Encode(en, ru).c_str());
    std::snprintf(en, sizeof(en), "Cooldown: %u -> %u s", old.cooldownMs / 1000, spec.cooldownMs / 1000);
    std::swprintf(ru, 256, L"Перезарядка: %u → %u с", old.cooldownMs / 1000, spec.cooldownMs / 1000);
    package.SetLiteralTextNode(shop::DetailsRows[1], Encode(en, ru).c_str());
    package.SetLiteralTextNode(shop::DetailsRows[2], inCart
        ? Encode("In cart. Select again to remove.", L"В корзине. Выберите повторно для удаления.").c_str()
        : isInstalled ? Encode("Installed", L"Установлено").c_str()
        : tier == WeaponTier::None
            ? Encode("Remove equipment. No refund; reinstalling requires a purchase.", L"Снять без возврата денег. Повторная установка — новая покупка.").c_str()
            : Encode("Add to cart. Checkout when leaving Equipment.", L"Добавьте в корзину. Подтвердите при выходе из оснащения.").c_str());
    const auto total = pending && *pending > installed ? GetSpikeStripTier(*pending).price - old.price : 0;
    std::snprintf(amount, sizeof(amount), "%u", total);
    package.SetLiteralTextNode(shop::TotalText, amount);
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
        m_shop.NotifyBase(
            screen, game::feng_message::ButtonPressed, option.GetBoundObject().GetNativeObject(), 0, 0);
        return;
    }
    const auto option = nfs::IconScrollerView(static_cast<native::IconScroller*>(screen)).GetCurrentOption();
    if (!option.IsValid()) return;
    const auto id = m_shop.GetOptionId(option.GetNativeObject());
    if (id > 3) return;
    const auto tier = static_cast<WeaponTier>(id);
    const auto previous = g_pGame->pEquipmentProfile->GetTier(context);
    const auto pending = PendingTier(context);
    if (tier == previous || (pending && *pending == tier)) m_cartTier.reset();
    else if (tier != WeaponTier::None && tier < previous)
    {
        Notice(screen, "This level is already owned.", L"Этот уровень уже куплен.");
        return;
    }
    else m_cartTier = tier;
    m_cartCar = context;
    Present(screen);
}

void CEquipmentShop::OpenCart(void* screen, bool leaveAfterCart)
{
    const auto found = m_screens.find(screen);
    auto* manager = nfs::FEngManagerView::Get().GetNativeObject();
    if (!manager || m_cartOwner || found == m_screens.end() || found->second.modal ||
        found->second.transitioning || !MatchesSelected(found->second.car)) return;
    found->second.modal = true;
    m_cartOwner = screen;
    m_leaveAfterCart = leaveAfterCart;
    m_shop.OpenCart();
}

bool CEquipmentShop::CanCreateCart() const
{
    return m_screens.find(m_cartOwner) != m_screens.end();
}

void CEquipmentShop::OnCartCreated(bool created)
{
    const auto owner = m_screens.find(m_cartOwner);
    if (!created && owner != m_screens.end()) owner->second.modal = false;
    m_cartOwner = nullptr;
}

void CEquipmentShop::OnSetupCart(void* screen)
{
    Screen state{};
    state.category = abi::CartCategory;
    state.car = m_screens.at(m_cartOwner).car;
    state.cartOwner = m_cartOwner;
    state.leaveAfterCart = m_leaveAfterCart;
    m_screens.emplace(screen, state);
    PresentCart(screen);
}

void CEquipmentShop::OnRefreshCart(void* screen)
{
    PresentCart(screen);
}

void CEquipmentShop::PresentCart(void* screen)
{
    const auto found = m_screens.find(screen);
    if (found == m_screens.end()) return;
    const auto& state = found->second;
    const auto pending = PendingTier(state.car);
    std::optional<nfs::ShopCartItem> item;
    if (pending)
    {
        const auto installed = g_pGame->pEquipmentProfile->GetTier(state.car);
        const auto index = *pending == WeaponTier::None ? 5u : 1u + static_cast<unsigned>(*pending);
        const char* level = nullptr;
        Text(this, abi::LabelBase + index, level);
        item.emplace();
        item->name = Encode("Spike strip: ", L"Полоса с шипами: ") + level;
        item->price = *pending > installed ? GetSpikeStripTier(*pending).price : 0;
        item->tradeIn = item->price ? GetSpikeStripTier(installed).price : 0;
        item->checked = state.checked;
    }
    std::uint32_t cash = 0;
    g_pGame->pEquipmentProfile->ReadCash(cash);
    m_shop.PresentCart(screen, item, cash);
}

void CEquipmentShop::CloseCart(void* screen, bool confirmed)
{
    const auto found = m_screens.find(screen);
    if (found == m_screens.end() || found->second.transitioning) return;
    const auto state = found->second;
    if (!state.checked) m_cartTier.reset();
    found->second.transitioning = true;
    const auto owner = m_screens.find(state.cartOwner);
    if (owner != m_screens.end()) owner->second.modal = false;
    m_shop.CloseCart();
    if (m_screens.find(state.cartOwner) == m_screens.end()) return;
    if (confirmed && state.leaveAfterCart && MatchesSelected(state.car))
    {
        m_screens.at(state.cartOwner).transitioning = true;
        m_shop.NotifyCategory(
            state.cartOwner, game::feng_message::PadBack, nullptr, 0, 0);
    }
    else Present(state.cartOwner);
}

void CEquipmentShop::OnNotifyCart(void* screen, std::uint32_t message)
{
    if (g_pGame->pUI->pDialogs->HandleResponse(Package(screen), screen, message)) return;
    const auto found = m_screens.find(screen);
    if (found == m_screens.end() || found->second.modal || found->second.transitioning) return;
    if (message == game::feng_message::PadBack) { CloseCart(screen, false); return; }
    if (message == game::feng_message::PadAccept)
    {
        if (!PendingTier(found->second.car) || !found->second.checked)
        {
            m_cartTier.reset();
            CloseCart(screen, true);
        }
        else Checkout(screen);
        return;
    }
    // Stock Remove toggles the checkmark; Clear All unchecks every item.
    // Unchecked entries are discarded when the cart closes.
    if (message == game::feng_message::PadButton4 || message == game::feng_message::PadButton5)
    {
        found->second.checked = message == game::feng_message::PadButton4 && !found->second.checked;
        PresentCart(screen);
    }
}

void CEquipmentShop::OnDestroyCart(void* screen)
{
    const auto found = m_screens.find(screen);
    if (found == m_screens.end()) return;
    const auto owner = m_screens.find(found->second.cartOwner);
    if (owner != m_screens.end()) owner->second.modal = false;
    m_screens.erase(found);
}

void CEquipmentShop::Checkout(void* screen)
{
    const auto found = m_screens.find(screen);
    if (found == m_screens.end() || found->second.modal || found->second.transitioning) return;
    const auto context = found->second.car;
    if (!MatchesSelected(context)) return;
    const auto pending = PendingTier(context);
    const auto previous = g_pGame->pEquipmentProfile->GetTier(context);
    if (!pending || !found->second.checked)
    {
        m_cartTier.reset();
        Notice(screen, "Equipment cart is empty.", L"Корзина оснащения пуста.");
        return;
    }
    const auto tier = *pending;
    const auto id = static_cast<unsigned>(tier);
    const auto cost = tier > previous ? GetSpikeStripTier(tier).price - GetSpikeStripTier(previous).price : 0;
    char en[256]{}; wchar_t ru[256]{};
    std::snprintf(en, sizeof(en), "Buy and install spike strip level %u for %u? Equipment is saved with your game.", id, cost);
    std::swprintf(ru, 256, L"Купить и установить шипы уровня %u за %u? Оснащение сохраняется вместе с игрой.", id, cost);
    nfs::YesNoDialog dialog;
    dialog.id = "buy_equipment"; dialog.ownerPackage = Package(screen);
    dialog.text = tier == WeaponTier::None
        ? Encode("Remove spike strip? No refund. Reinstalling requires a new purchase.",
                 L"Снять полосу с шипами? Деньги не возвращаются. Для повторной установки потребуется новая покупка.")
        : Encode(en, ru);
    const auto clear = [this, screen]() { auto i = m_screens.find(screen); if (i != m_screens.end()) i->second.modal = false; };
    dialog.onNo = [clear](void*) { clear(); };
    dialog.onDismiss = dialog.onNo; dialog.onInvalidated = clear;
    dialog.onYes = [this, context, tier, previous, screen, clear](void* sender)
    {
        clear();
        if (sender != screen || m_screens.find(screen) == m_screens.end() || !MatchesSelected(context) ||
            g_pGame->pEquipmentProfile->GetTier(context) != previous || PendingTier(context) != tier) return;
        const auto result = tier == WeaponTier::None
            ? (g_pGame->pEquipmentProfile->Remove(context) ? EquipmentPurchase::Purchased : EquipmentPurchase::Unavailable)
            : g_pGame->pEquipmentProfile->Purchase(context, tier);
        if (result == EquipmentPurchase::Purchased || result == EquipmentPurchase::AlreadyOwned)
        {
            m_cartTier.reset();
            CloseCart(screen, true);
            return;
        }
        PresentCart(screen);
        if (result == EquipmentPurchase::InsufficientCash) Notice(screen, "Not enough cash.", L"Недостаточно денег.");
        else if (result == EquipmentPurchase::Unavailable) Notice(screen, "Purchase unavailable.", L"Покупка недоступна.");
    };
    found->second.modal = true;
    if (!g_pGame->pUI->pDialogs->ShowYesNo(dialog).IsAccepted()) clear();
}

void CEquipmentShop::OnNotify(void* screen, std::uint32_t message, void* object, std::uint32_t p1, std::uint32_t p2)
{
    if (g_pGame->pUI->pDialogs->HandleResponse(Package(screen), screen, message)) return;
    const auto found = m_screens.find(screen);
    if (found == m_screens.end() || found->second.modal) return;
    if (message == game::feng_message::ExitComplete)
    {
        // Includes the parent's reconstruction on Back and the option's React
        // on forward navigation. BaseNotify alone omits the former.
        m_shop.NotifyCategory(screen, message, object, p1, p2);
        return;
    }
    if (message == shop::ViewCart || message == shop::ViewCartAlternate)
    {
        OpenCart(screen, false);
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
        if (found->second.category == abi::Category && PendingTier(found->second.car))
        {
            OpenCart(screen, true);
            return;
        }
        found->second.transitioning = true;
        m_shop.NotifyCategory(screen, message, object, p1, p2);
        return;
    }
    const nfs::IconScrollerView carousel(static_cast<native::IconScroller*>(screen));
    const auto option = carousel.GetCurrentOption();
    if (!option.IsValid()) return;
    if (accept)
    {
        if (carousel.IsAcceptEnabled() && option.CanActivate() &&
            (message == game::feng_message::PadAccept || option.GetBoundObject().GetNativeObject() == object))
            Activate(screen);
        return; // Never allow the native category/part purchase path.
    }
    m_shop.NotifyBase(screen, message, object, p1, p2);
}

void CEquipmentShop::OnDestroy(void* screen)
{
    auto& screens = m_screens;
    if (m_cartOwner == screen) m_cartOwner = nullptr;
    for (auto& entry : screens)
        if (entry.second.cartOwner == screen) entry.second.cartOwner = nullptr;
    screens.erase(screen);
}

bool CPA_FASTCALL CEquipmentShop::RemoveCar(native::PlayerCarDatabase* cars, void*, std::uint32_t key, std::uint32_t flags, bool career)
{
    using Remove = bool(CPA_THISCALL*)(native::PlayerCarDatabase*, std::uint32_t, std::uint32_t, bool);
    const bool removed = reinterpret_cast<Remove>(g_pGame->pEquipmentShop->m_remove.trampoline)(cars, key, flags, career);
    if (removed) g_pGame->pEquipmentProfile->OnCarRemoved(cars, key);
    return removed;
}
} // namespace cpa
