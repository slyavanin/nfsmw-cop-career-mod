#pragma once
#include "weapon/equipment_profile.hpp"
#include "ui/shop/shop.hpp"
#include "platform/calling_conventions.hpp"
#include <array>
#include <map>
#include <optional>

namespace cpa
{
// Equipment selections, pending changes and checkout rules. Native shop
// controllers and resource restoration belong to CShop.
class CEquipmentShop final : private nfs::ShopClient
{
public:
    bool Install();

private:
    struct Screen
    {
        EquipmentCar car{};
        std::uint32_t category = 0;
        bool modal = false;
        bool transitioning = false;
        bool hasInput = false;
        std::uint32_t lastInput = 0;
        void* cartOwner = nullptr;
        bool leaveAfterCart = false;
        EquipmentId equipment = 0;
        std::size_t cartSelection = 0;
    };
    void OnMainCategories(void* screen) override;
    void OnSetup(void* screen, std::uint32_t category) override;
    void OnRefresh(void* screen) override;
    void OnNotify(void* screen, std::uint32_t message, void* object, std::uint32_t p1, std::uint32_t p2) override;
    void OnDestroy(void* screen) override;
    void OnReact(std::uint32_t option) override;
    bool CanCreateCart() const override;
    void OnCartCreated(bool created) override;
    void OnSetupCart(void* screen) override;
    void OnRefreshCart(void* screen) override;
    void OnNotifyCart(void* screen, std::uint32_t message) override;
    void OnDestroyCart(void* screen) override;
    static bool CPA_FASTCALL RemoveCar(native::PlayerCarDatabase* cars, void*, std::uint32_t key, std::uint32_t flags, bool career);
    static bool Text(void* owner, std::uint32_t hash, const char*& result);
    bool CaptureSelected(EquipmentCar& car);
    bool MatchesSelected(const EquipmentCar& car);
    void Activate(void* screen);
    void Checkout(void* screen);
    void OpenCart(void* screen, bool leaveAfterCart);
    void CloseCart(void* screen, bool confirmed);
    void PresentCart(void* screen);
    void ValidateCart(const EquipmentCar& car);
    std::optional<WeaponTier> PendingTier(const EquipmentCar& car, EquipmentId id);
    Equipment* GetSelectedEquipment(void* screen) const;
    std::vector<EquipmentChange> GetChanges(const EquipmentCar& car);
    std::uint64_t GetTotal(const EquipmentCar& car);
    void Present(void* screen);
    void Notice(void* screen, const char* english, const wchar_t* russian);
    std::string Encode(const char* english, const wchar_t* russian) const;
    nfs::CShop m_shop;
    FunctionDetour m_remove;
    void* m_cartOwner = nullptr;
    bool m_leaveAfterCart = false;
    EquipmentCar m_cartCar{};
    struct PendingChange { WeaponTier tier; bool checked; };
    std::map<EquipmentId, PendingChange> m_pending;
    EquipmentId m_selectedEquipment = 0;
    std::map<std::uint32_t, std::array<char, 128>> m_labels;
    std::map<void*, Screen> m_screens;
    bool m_installed = false;
};
} // namespace cpa
