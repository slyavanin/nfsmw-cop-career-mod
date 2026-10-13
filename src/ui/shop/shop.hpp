#pragma once
#include "platform/function_detour.hpp"
#include "platform/calling_conventions.hpp"
#include <array>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace cpa::nfs
{
// Extension callbacks contain no native calling convention. Unregistered shop
// categories and carts always keep their original controllers.
class ShopClient
{
public:
    virtual ~ShopClient() = default;
    virtual void OnMainCategories(void* screen) = 0;
    virtual void OnSetup(void* screen, std::uint32_t category) = 0;
    virtual void OnRefresh(void* screen) = 0;
    virtual void OnNotify(void* screen, std::uint32_t message, void* object, std::uint32_t p1, std::uint32_t p2) = 0;
    virtual void OnDestroy(void* screen) = 0;
    virtual void OnReact(std::uint32_t option) = 0;
    virtual bool CanCreateCart() const = 0;
    virtual void OnCartCreated(bool created) = 0;
    virtual void OnSetupCart(void* screen) = 0;
    virtual void OnRefreshCart(void* screen) = 0;
    virtual void OnNotifyCart(void* screen, std::uint32_t message) = 0;
    virtual void OnDestroyCart(void* screen) = 0;
};

struct ShopCategories
{
    std::uint32_t category;
    std::uint32_t performance;
    std::uint32_t cart;
};

// Presentation of the extension's single cart position; no inventory or pricing
// rules are owned by the native shop adapter.
struct ShopCartItem
{
    std::string name;
    std::uint32_t price = 0;
    std::uint32_t tradeIn = 0;
    bool checked = true;
};

// One process-lifetime registration, matching the native factory hooks. The
// client must outlive the installed adapter; all native objects remain borrowed.
class CShop final
{
public:
    bool Install(ShopClient& client, ShopCategories categories);
    bool AddOption(void* screen, std::uint32_t label, std::uint32_t id, std::uint32_t icon);
    static const char* GetPackageName(void* screen);
    static bool ReadSelectedCarKey(std::uint32_t& key);
    static std::uint32_t GetOptionId(void* option);
    static void SetParent(void* screen, const char* package, std::uint32_t category);
    static void FinalizeOptions(void* screen);
    static void OpenCategory(const char* package, std::uint32_t category);
    void OpenCart();
    static void CloseCart();
    static void RefreshCategory(void* screen);
    static void NotifyCategory(void* screen, std::uint32_t message, void* object = nullptr, std::uint32_t p1 = 0, std::uint32_t p2 = 0);
    static void NotifyBase(void* screen, std::uint32_t message, void* object, std::uint32_t p1 = 0, std::uint32_t p2 = 0);
    void PresentCart(void* screen, const std::optional<ShopCartItem>& item, std::uint32_t cash);

private:
    struct CartNode
    {
        std::uint32_t hash = 0;
        bool visible = false;
        float x = 0, y = 0, scaleX = 1, scaleY = 1;
        float anchorX = 0;
    };
    void CaptureCategory(void* screen);
    void RestoreCategory(void* screen);
    void CaptureCart(void* screen);
    void RestoreCart(void* screen);
    static void CPA_FASTCALL MainCategories(void* screen, void*);
    static void CPA_FASTCALL Setup(void* screen, void*);
    static void CPA_FASTCALL Refresh(void* screen, void*);
    static void CPA_FASTCALL Notify(void* screen, void*, std::uint32_t message, void* object, std::uint32_t p1, std::uint32_t p2);
    static void* CPA_FASTCALL Destroy(void* screen, void*, std::uint32_t flags);
    static std::uint32_t CPA_FASTCALL React(void* option, void*, const char*, std::uint32_t message, void*, std::uint32_t, std::uint32_t);
    static void* CPA_CDECL CreatePerformance(void* data);
    static void* CPA_CDECL CreateCart(void* data);
    static void CPA_FASTCALL SetupCart(void* screen, void*);
    static void CPA_FASTCALL RefreshCart(void* screen, void*);
    static void CPA_FASTCALL NotifyCart(void* screen, void*, std::uint32_t message, void*, std::uint32_t, std::uint32_t);
    static void* CPA_FASTCALL DestroyCart(void* screen, void*, std::uint32_t flags);
    static CShop* s_active;
    ShopClient* m_client = nullptr;
    ShopCategories m_categories{};
    FunctionDetour m_main, m_setup, m_performanceFactory, m_cartFactory, m_cartSetup;
    std::array<void*, 3> m_optionVTable{};
    std::array<void*, 5> m_screenVTable{};
    std::array<void*, 4> m_cartVTable{};
    std::map<void*, std::array<bool, 5>> m_categoryVisibility;
    std::map<void*, std::vector<CartNode>> m_cartNodes;
    bool m_constructingCart = false;
};
} // namespace cpa::nfs
