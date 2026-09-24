#include "vehicle/vehicle_prices.hpp"
#include "platform/function_detour.hpp"
#include "platform/mw05/garage_hooks.hpp"
#include "platform/mw05/vehicle_customization.hpp"

namespace cpa::nfs
{
namespace
{
FunctionDetour carPriceHook, partPriceHook;
VehiclePrices::CarPriceOverride carPriceOverride = nullptr;
VehiclePrices::PartPriceOverride partPriceOverride = nullptr;
using CarPriceFn = std::uint32_t(CPA_THISCALL*)(native::FECarRecord*);
using PartPriceFn = int(CPA_THISCALL*)(native::CarCustomizeManager*, const native::SelectablePart*);

std::uint32_t CPA_FASTCALL GetCarPrice(native::FECarRecord* record, void*)
{
    std::uint32_t price = 0;
    if (carPriceOverride && carPriceOverride(CarRecordView(record), price))
    {
        return price;
    }
    return reinterpret_cast<CarPriceFn>(carPriceHook.trampoline)(record);
}

int CPA_FASTCALL GetPartPrice(native::CarCustomizeManager* manager, void*, const native::SelectablePart* part)
{
    int price = 0;
    if (partPriceOverride && partPriceOverride(
            CarCustomizeManagerView(manager),
            SelectablePartView(part),
            price
        ) && price >= 0)
    {
        return price;
    }
    return reinterpret_cast<PartPriceFn>(partPriceHook.trampoline)(manager, part);
}
} // namespace
bool VehiclePrices::SetCarPriceOverride(CarPriceOverride provider)
{
    if (provider && !carPriceHook.address && !carPriceHook.Attach(
            game::address::function::GetDealerCarPrice,
            reinterpret_cast<const void*>(&GetCarPrice),
            game::mw05::GarageHooks::GetDealerCarPriceSignature,
            sizeof(game::mw05::GarageHooks::GetDealerCarPriceSignature)
        ))
    {
        return false;
    }
    carPriceOverride = provider;
    return true;
}

bool VehiclePrices::SetPartPriceOverride(PartPriceOverride provider)
{
    using Profile = game::mw05::VehicleCustomization;
    if (provider && !partPriceHook.address && !partPriceHook.Attach(
            Profile::GetPartPrice,
            reinterpret_cast<const void*>(&GetPartPrice),
            Profile::GetPartPriceSignature,
            sizeof(Profile::GetPartPriceSignature)
        ))
    {
        return false;
    }
    partPriceOverride = provider;
    return true;
}
} // namespace cpa::nfs
