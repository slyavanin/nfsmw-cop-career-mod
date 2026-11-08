#include "platform/sdk.hpp"
#include "weapon/equipment_shop.hpp"
#include "game/game.hpp"
#include <NFSMODSDK/Game.MW05/Weapon/EquipmentAbi.h>
#include <NFSMODSDK/Game.MW05/Frontend/ShopAbi.h>
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <NFSMODSDK/Game.MW05/Frontend/IconScroller.h>
#include <NFSMODSDK/Game.MW05/Frontend/FEngManager.h>
#include <cstdio>
#include <cwchar>
#include <iterator>

namespace cpa
{
namespace
{
namespace abi = mw05::abi::equipment;
namespace shop = mw05::abi::shop;
const char* Package(void* screen)
{
    return nfs::CShop::GetPackageName(screen);
}
constexpr const char* CategoryPackage = "CustomizeCategory.fng";
constexpr const char* TierPackage = "CustomizePerformance.fng";
constexpr std::uint32_t EquipmentOptionBase = 0x7900;
constexpr std::uint32_t EquipmentLabelBase = abi::LabelBase + 0x100;
}

bool CEquipmentShop::Install()
{
    if (m_installed) return true;
    if (!g_pGame->pCareer->GetPoliceCareerProfile().IsInstalled() || !g_pGame->pCareer->pGarage->IsReady() ||
        !IsEquipmentCatalogValid() ||
        !GameMemory::MatchesCode(abi::RemoveCar, abi::RemoveSignature) ||
        !GameMemory::MatchesCode(abi::DebitCash, abi::DebitSignature)) return false;
    auto& language = *g_pGame->pUI->pLanguage;
    if (!language.AddTextSource(&Text, this)) return false;
    // Register Equipment only after its profile invalidation hook is ready.
    if (!m_remove.Attach(abi::RemoveCar, reinterpret_cast<void*>(&RemoveCar), abi::RemoveSignature, sizeof(abi::RemoveSignature)) ||
        !m_shop.Install(*this, {abi::Category, abi::TierCategory, abi::CartCategory}))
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
    if (g_pGame->pUI->pLanguage->IsLanguage(mw05::frontend_language::Russian) &&
        g_pGame->pUI->pLanguage->EncodeText(russian, buffer, sizeof(buffer))) return buffer;
    return english;
}

bool CEquipmentShop::Text(void* owner, std::uint32_t hash, const char*& result)
{
    EquipmentText text{};
    if (hash == abi::LabelBase) text = {"Equipment", L"Оснащение"};
    else if (hash > abi::LabelBase && hash <= abi::LabelBase + 4)
        text = GetEquipmentTierName(static_cast<WeaponTier>(hash - abi::LabelBase - 1));
    else if (hash >= EquipmentLabelBase && hash - EquipmentLabelBase < GetEquipmentCatalog().size())
        text = GetEquipmentCatalog()[hash - EquipmentLabelBase]->GetName();
    else return false;
    auto& self = *static_cast<CEquipmentShop*>(owner);
    auto& buffer = self.m_labels[hash];
    const auto value = self.Encode(text.english, text.russian);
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
    if (id == abi::Category) { m_shop.OpenCategory(CategoryPackage, abi::Category); return; }
    const auto index = id - EquipmentOptionBase;
    if (index >= GetEquipmentCatalog().size()) return;
    auto* equipment = GetEquipmentCatalog()[index];
    if (!equipment->IsAvailable()) return;
    m_selectedEquipment = equipment->GetId();
    m_shop.OpenCategory(TierPackage, abi::TierCategory);
}

void CEquipmentShop::ValidateCart(const EquipmentCar& car)
{
    if (!m_pending.empty() && (m_cartCar.profileRevision != car.profileRevision ||
        m_cartCar.car.key != car.car.key || !g_pGame->pEquipmentProfile->IsCurrent(m_cartCar))) m_pending.clear();
}

std::optional<WeaponTier> CEquipmentShop::PendingTier(const EquipmentCar& car, EquipmentId id)
{
    ValidateCart(car);
    const auto found = m_pending.find(id);
    return found == m_pending.end() ? std::nullopt : std::optional<WeaponTier>(found->second.tier);
}

Equipment* CEquipmentShop::GetSelectedEquipment(void* screen) const
{
    const auto found = m_screens.find(screen);
    if (found == m_screens.end()) return nullptr;
    if (found->second.category != abi::Category) return FindEquipment(found->second.equipment);
    const auto option = nfs::IconScroller(static_cast<native::IconScroller*>(screen)).GetCurrentOption();
    if (!option.IsValid()) return nullptr;
    const auto index = m_shop.GetOptionId(option.GetNativeObject()) - EquipmentOptionBase;
    return index < GetEquipmentCatalog().size() ? GetEquipmentCatalog()[index] : nullptr;
}

std::vector<EquipmentChange> CEquipmentShop::GetChanges(const EquipmentCar& car)
{
    ValidateCart(car);
    std::vector<EquipmentChange> changes;
    for (const auto& item : m_pending)
        if (item.second.checked)
            changes.push_back({item.first, g_pGame->pEquipmentProfile->GetTier(car, item.first), item.second.tier});
    return changes;
}

std::uint64_t CEquipmentShop::GetTotal(const EquipmentCar& car)
{
    std::uint64_t total = 0;
    for (const auto& change : GetChanges(car))
        if (const auto* equipment = FindEquipment(change.id); equipment && change.tier > change.previous)
            total += equipment->GetTier(change.tier).price - equipment->GetTier(change.previous).price;
    return total;
}

void CEquipmentShop::OnSetup(void* screen, std::uint32_t category)
{
    // Avoid duplicate native ownership if Setup is requested again on this instance.
    if (m_screens.find(screen) != m_screens.end()) { Present(screen); return; }
    Screen state{};
    state.category = category;
    state.equipment = category == abi::TierCategory ? m_selectedEquipment : 0;
    CaptureSelected(state.car);
    m_screens.emplace(screen, state);
    m_shop.SetParent(screen, category == abi::Category ? "CustomizeMain.fng" : CategoryPackage,
        category == abi::Category ? 0 : abi::Category);
    bool populated = false;
    if (category == abi::Category)
    {
        const auto& catalog = GetEquipmentCatalog();
        for (std::size_t i = 0; i < catalog.size(); ++i)
            if (catalog[i]->IsAvailable())
                populated = m_shop.AddOption(screen, EquipmentLabelBase + i, EquipmentOptionBase + i, catalog[i]->GetIcon()) || populated;
    }
    else
    {
        populated = m_shop.AddOption(screen, abi::LabelBase + 1, 0, abi::UpgradeIcon);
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
    const nfs::IconScroller carousel(static_cast<native::IconScroller*>(screen));
    if (!carousel.GetCurrentOption().IsValid()) return;
    m_shop.RefreshCategory(screen);
    const nfs::CFEngPackage package(packageName);
    const auto& state = found->second;
    const auto* equipment = GetSelectedEquipment(screen);
    if (!equipment) return;
    const auto name = equipment->GetName();
    const auto title = state.category == abi::Category ? Encode("Equipment", L"Оснащение") : Encode(name.english, name.russian);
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
    std::snprintf(amount, sizeof(amount), "%llu", static_cast<unsigned long long>(GetTotal(state.car)));
    package.SetLiteralTextNode(shop::TotalText, amount);
    if (state.category != abi::TierCategory)
    {
        const auto pending = PendingTier(state.car, equipment->GetId());
        const bool installed = g_pGame->pEquipmentProfile->GetTier(state.car, equipment->GetId()) != WeaponTier::None;
        package.SetObjectVisible(shop::StatusIcon, pending.has_value() || installed);
        if (pending.has_value() || installed)
            package.SetTextureNode(shop::StatusIcon, pending.has_value() ? shop::CartTexture : shop::InstalledTexture);
        return;
    }
    const auto id = m_shop.GetOptionId(carousel.GetCurrentOption().GetNativeObject());
    if (id > 3) return;
    const auto tier = static_cast<WeaponTier>(id);
    const auto installed = g_pGame->pEquipmentProfile->GetTier(state.car, equipment->GetId());
    const auto& spec = equipment->GetTier(tier);
    const auto& old = equipment->GetTier(installed);
    std::snprintf(amount, sizeof(amount), "%u", tier > installed ? old.price : 0);
    package.SetLiteralTextNode(shop::TradeInText, amount);
    std::snprintf(amount, sizeof(amount), "%u", tier > installed ? spec.price : 0);
    package.SetLiteralTextNode(shop::CostText, amount);
    const auto pending = PendingTier(state.car, equipment->GetId());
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
    const auto details = equipment->GetDetails(installed, tier);
    for (std::size_t i = 0; i < details.size(); ++i)
        package.SetLiteralTextNode(shop::DetailsRows[i], Encode(details[i].english.c_str(), details[i].russian.c_str()).c_str());
    package.SetLiteralTextNode(shop::DetailsRows[2], inCart
        ? Encode("In cart. Select again to remove.", L"В корзине. Выберите повторно для удаления.").c_str()
        : isInstalled ? Encode("Installed", L"Установлено").c_str()
        : tier == WeaponTier::None
            ? Encode("Remove equipment. No refund; reinstalling requires a purchase.", L"Снять без возврата денег. Повторная установка — новая покупка.").c_str()
            : Encode("Add to cart. Checkout when leaving Equipment.", L"Добавьте в корзину. Подтвердите при выходе из оснащения.").c_str());
    std::snprintf(amount, sizeof(amount), "%llu", static_cast<unsigned long long>(GetTotal(state.car)));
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
        const auto option = nfs::IconScroller(static_cast<native::IconScroller*>(screen)).GetCurrentOption();
        found->second.transitioning = true;
        m_shop.NotifyBase(
            screen, mw05::feng_message::ButtonPressed, option.GetBoundObject().GetNativeObject(), 0, 0);
        return;
    }
    const auto option = nfs::IconScroller(static_cast<native::IconScroller*>(screen)).GetCurrentOption();
    if (!option.IsValid()) return;
    const auto id = m_shop.GetOptionId(option.GetNativeObject());
    if (id > 3) return;
    const auto tier = static_cast<WeaponTier>(id);
    const auto* equipment = GetSelectedEquipment(screen);
    if (!equipment || !equipment->IsAvailable()) return;
    const auto previous = g_pGame->pEquipmentProfile->GetTier(context, equipment->GetId());
    const auto pending = PendingTier(context, equipment->GetId());
    if (tier == previous || (pending && *pending == tier)) m_pending.erase(equipment->GetId());
    else if (tier != WeaponTier::None && tier < previous)
    {
        Notice(screen, "This level is already owned.", L"Этот уровень уже куплен.");
        return;
    }
    else m_pending[equipment->GetId()] = {tier, true};
    m_cartCar = context;
    Present(screen);
}

void CEquipmentShop::OpenCart(void* screen, bool leaveAfterCart)
{
    const auto found = m_screens.find(screen);
    auto* manager = nfs::FEngManager::Get().GetNativeObject();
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
    auto& state = found->second;
    ValidateCart(state.car);
    std::vector<nfs::ShopCartItem> items;
    for (const auto& pending : m_pending)
    {
        const auto* equipment = FindEquipment(pending.first);
        if (!equipment) return; // Catalog instances live for the process.
        const auto installed = g_pGame->pEquipmentProfile->GetTier(state.car, pending.first);
        const auto name = equipment->GetName();
        const auto level = GetEquipmentTierName(pending.second.tier);
        nfs::ShopCartItem item;
        item.name = Encode(name.english, name.russian) + ": " + Encode(level.english, level.russian);
        item.price = pending.second.tier > installed ? equipment->GetTier(pending.second.tier).price : 0;
        item.tradeIn = item.price ? equipment->GetTier(installed).price : 0;
        item.checked = pending.second.checked;
        items.push_back(std::move(item));
    }
    if (state.cartSelection >= items.size()) state.cartSelection = items.empty() ? 0 : items.size() - 1;
    std::uint32_t cash = 0;
    g_pGame->pEquipmentProfile->ReadCash(cash);
    m_shop.PresentCart(screen, items, state.cartSelection, cash);
}

void CEquipmentShop::CloseCart(void* screen, bool confirmed)
{
    const auto found = m_screens.find(screen);
    if (found == m_screens.end() || found->second.transitioning) return;
    const auto state = found->second;
    for (auto it = m_pending.begin(); it != m_pending.end();)
        if (!it->second.checked) it = m_pending.erase(it); else ++it;
    found->second.transitioning = true;
    const auto owner = m_screens.find(state.cartOwner);
    if (owner != m_screens.end()) owner->second.modal = false;
    m_shop.CloseCart();
    if (m_screens.find(state.cartOwner) == m_screens.end()) return;
    if (confirmed && state.leaveAfterCart && MatchesSelected(state.car))
    {
        m_screens.at(state.cartOwner).transitioning = true;
        m_shop.NotifyCategory(
            state.cartOwner, mw05::feng_message::PadBack, nullptr, 0, 0);
    }
    else Present(state.cartOwner);
}

void CEquipmentShop::OnNotifyCart(void* screen, std::uint32_t message)
{
    if (g_pGame->pUI->pDialogs->HandleResponse(Package(screen), screen, message)) return;
    const auto found = m_screens.find(screen);
    if (found == m_screens.end() || found->second.modal || found->second.transitioning) return;
    ValidateCart(found->second.car);
    if (message == mw05::feng_message::PadBack) { CloseCart(screen, false); return; }
    if (message == mw05::feng_message::PadAccept)
    {
        if (GetChanges(found->second.car).empty()) { m_pending.clear(); CloseCart(screen, true); }
        else Checkout(screen);
        return;
    }
    if (m_pending.empty()) return;
    auto& selected = found->second.cartSelection;
    if (selected >= m_pending.size()) selected = m_pending.size() - 1;
    if (message == mw05::feng_message::PadUp) { if (selected) --selected; }
    else if (message == mw05::feng_message::PadDown) { if (selected + 1 < m_pending.size()) ++selected; }
    else if (message == mw05::feng_message::PadButton4)
    {
        auto item = m_pending.begin();
        std::advance(item, selected);
        item->second.checked = !item->second.checked;
    }
    else if (message == mw05::feng_message::PadButton5)
        for (auto& item : m_pending) item.second.checked = false;
    else return;
    PresentCart(screen);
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
    const auto changes = GetChanges(context);
    if (changes.empty()) return;
    const auto cost = GetTotal(context);
    char en[256]{}; wchar_t ru[256]{};
    std::snprintf(en, sizeof(en), "Confirm equipment changes for %llu? Removed equipment is not refunded; reinstalling requires a new purchase.",
        static_cast<unsigned long long>(cost));
    std::swprintf(ru, 256, L"Подтвердить изменения оснащения за %llu? Снятие без возврата денег; повторная установка требует новой покупки.",
        static_cast<unsigned long long>(cost));
    nfs::YesNoDialog dialog;
    dialog.id = "buy_equipment"; dialog.ownerPackage = Package(screen); dialog.text = Encode(en, ru);
    const auto clear = [this, screen]() { auto i = m_screens.find(screen); if (i != m_screens.end()) i->second.modal = false; };
    dialog.onNo = [clear](void*) { clear(); };
    dialog.onDismiss = dialog.onNo; dialog.onInvalidated = clear;
    dialog.onYes = [this, context, changes, screen, clear](void* sender)
    {
        clear();
        if (sender != screen || m_screens.find(screen) == m_screens.end() || !MatchesSelected(context)) return;
        const auto current = GetChanges(context);
        if (current.size() != changes.size()) return;
        for (std::size_t i = 0; i < changes.size(); ++i)
            if (current[i].id != changes[i].id || current[i].previous != changes[i].previous || current[i].tier != changes[i].tier) return;
        const auto result = g_pGame->pEquipmentProfile->ApplyChanges(context, changes);
        if (result == EquipmentPurchase::Purchased || result == EquipmentPurchase::AlreadyOwned)
        {
            m_pending.clear();
            CloseCart(screen, true);
            return;
        }
        PresentCart(screen);
        if (result == EquipmentPurchase::InsufficientCash) Notice(screen, "Not enough cash.", L"Недостаточно денег.");
        else if (result == EquipmentPurchase::EquipmentLimit)
            Notice(screen, "Only two equipment items can be installed. Remove one before installing another.",
                L"Можно установить только два оснащения. Снимите одно перед установкой другого.");
        else Notice(screen, "Purchase unavailable.", L"Покупка недоступна.");
    };
    found->second.modal = true;
    if (!g_pGame->pUI->pDialogs->ShowYesNo(dialog).IsAccepted()) clear();
}

void CEquipmentShop::OnNotify(void* screen, std::uint32_t message, void* object, std::uint32_t p1, std::uint32_t p2)
{
    if (g_pGame->pUI->pDialogs->HandleResponse(Package(screen), screen, message)) return;
    const auto found = m_screens.find(screen);
    if (found == m_screens.end() || found->second.modal) return;
    if (message == mw05::feng_message::ExitComplete)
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
    const bool back = message == mw05::feng_message::PadBack;
    const bool accept = message == mw05::feng_message::PadAccept || message == mw05::feng_message::ButtonPressed;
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
        if (!nfs::IconScroller(static_cast<native::IconScroller*>(screen)).IsAcceptEnabled()) return;
        ValidateCart(found->second.car);
        if (found->second.category == abi::Category && !m_pending.empty())
        {
            OpenCart(screen, true);
            return;
        }
        found->second.transitioning = true;
        m_shop.NotifyCategory(screen, message, object, p1, p2);
        return;
    }
    const nfs::IconScroller carousel(static_cast<native::IconScroller*>(screen));
    const auto option = carousel.GetCurrentOption();
    if (!option.IsValid()) return;
    if (accept)
    {
        if (carousel.IsAcceptEnabled() && option.CanActivate() &&
            (message == mw05::feng_message::PadAccept || option.GetBoundObject().GetNativeObject() == object))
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

bool NFSMOD_FASTCALL CEquipmentShop::RemoveCar(native::PlayerCarDatabase* cars, void*, std::uint32_t key, std::uint32_t flags, bool career)
{
    using Remove = bool(NFSMOD_THISCALL*)(native::PlayerCarDatabase*, std::uint32_t, std::uint32_t, bool);
    const bool removed = reinterpret_cast<Remove>(g_pGame->pEquipmentShop->m_remove.trampoline)(cars, key, flags, career);
    if (removed) g_pGame->pEquipmentProfile->OnCarRemoved(cars, key);
    return removed;
}
} // namespace cpa
