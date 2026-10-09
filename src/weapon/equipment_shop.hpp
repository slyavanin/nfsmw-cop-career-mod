#pragma once
#include "weapon/equipment_profile.hpp"
#include "platform/function_detour.hpp"
#include "platform/calling_conventions.hpp"
#include <array>
#include <map>

namespace cpa
{
// Owns adapters only; native screens/options and FNG packages remain game-owned.
class CEquipmentShop final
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
        std::array<bool, 5> stockVisible{};
    };
    static void CPA_FASTCALL MainCategories(void* screen, void*);
    static void CPA_FASTCALL Setup(void* screen, void*);
    static void* CPA_CDECL CreatePerformance(void* data);
    static void CPA_FASTCALL Notify(void* screen, void*, std::uint32_t message, void* object, std::uint32_t p1, std::uint32_t p2);
    static void CPA_FASTCALL Refresh(void* screen, void*);
    static void* CPA_FASTCALL Destroy(void* screen, void*, std::uint32_t flags);
    static std::uint32_t CPA_FASTCALL React(void* option, void*, const char* package, std::uint32_t message,
                                         void* object, std::uint32_t p1, std::uint32_t p2);
    static bool CPA_FASTCALL RemoveCar(native::PlayerCarDatabase* cars, void*, std::uint32_t key, std::uint32_t flags, bool career);
    static bool Text(void* owner, std::uint32_t hash, const char*& result);
    bool AddOption(void* screen, std::uint32_t label, std::uint32_t id, std::uint32_t icon);
    bool CaptureSelected(EquipmentCar& car);
    bool MatchesSelected(const EquipmentCar& car);
    void Activate(void* screen);
    void Checkout(void* screen);
    WeaponTier PendingTier(const EquipmentCar& car);
    void Present(void* screen);
    void Open(const char* package, std::uint32_t category);
    void Notice(void* screen, const char* english, const wchar_t* russian);
    std::string Encode(const char* english, const wchar_t* russian) const;
    FunctionDetour m_main, m_setup, m_remove, m_performanceFactory;
    EquipmentCar m_cartCar{};
    WeaponTier m_cartTier = WeaponTier::None;
    std::array<void*, 3> m_optionVTable{};
    std::array<void*, 5> m_screenVTable{};
    std::array<std::array<char, 128>, 5> m_labels{};
    std::map<void*, Screen> m_screens;
    bool m_installed = false;
};
} // namespace cpa
