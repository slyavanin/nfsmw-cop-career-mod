#include "vehicle/vehicle_prices.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Career/GarageHooksAbi.h>
#include <NFSMODSDK/Game.MW05/Vehicle/VehicleCustomizationAbi.h>

namespace cpa::nfs
{
namespace
{
FunctionDetour carPriceHook, partPriceHook;
VehiclePrices::CarPriceOverride carPriceOverride = nullptr;
VehiclePrices::PartPriceOverride partPriceOverride = nullptr;
using CarPriceFn = std::uint32_t(NFSMOD_THISCALL*)(native::FECarRecord*);
using PartPriceFn = int(NFSMOD_THISCALL*)(native::CarCustomizeManager*, const native::SelectablePart*);

std::uint32_t NFSMOD_FASTCALL GetCarPrice(native::FECarRecord* record, void*)
{
    std::uint32_t price = 0;
    if (carPriceOverride && carPriceOverride(CarRecord(record), price))
    {
        return price;
    }
    return reinterpret_cast<CarPriceFn>(carPriceHook.trampoline)(record);
}

int NFSMOD_FASTCALL GetPartPrice(native::CarCustomizeManager* manager, void*, const native::SelectablePart* part)
{
    int price = 0;
    if (partPriceOverride && partPriceOverride(
            CarCustomizeManager(manager),
            SelectablePart(part),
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
            mw05::address::function::GetDealerCarPrice,
            reinterpret_cast<const void*>(&GetCarPrice),
            mw05::abi::GarageHooks::GetDealerCarPriceSignature,
            sizeof(mw05::abi::GarageHooks::GetDealerCarPriceSignature)
        ))
    {
        return false;
    }
    carPriceOverride = provider;
    return true;
}

bool VehiclePrices::SetPartPriceOverride(PartPriceOverride provider)
{
    using Profile = mw05::abi::VehicleCustomization;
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
