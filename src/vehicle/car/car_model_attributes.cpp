#include <NFSMODSDK/Game.MW05/Abi/CarModelAttributes.h>
#include "vehicle/car/car_model_attributes.hpp"
#include "vehicle/car/pvehicle_attributes.hpp"

#include <array>
#include "vehicle/car/car_type_database.hpp"
#include <cstring>
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
namespace
{
template <std::size_t N>
bool MatchesModelSignature(std::uintptr_t address, const std::uint8_t (&expected)[N])
{
    const auto* code = reinterpret_cast<const void*>(GameMemory::Rebase(address));
    return GameMemory::IsExecutableAddress(code) && GameMemory::IsReadable(code, N) && !std::memcmp(code, expected, N);
}
} // namespace

bool CarModelAttributes::IsAvailable()
{
    // Verify once for this loaded executable; none of these entrypoints is patched by this mod.
    static const bool available =
    MatchesModelSignature(mw05::address::function::BuildStringHash, mw05::abi::CarModelAttributes::ModelNameHashSignature) &&
    MatchesModelSignature(
        mw05::address::function::AttribFindCollection,
        mw05::abi::CarModelAttributes::FindCollectionSignature
    ) && MatchesModelSignature(
        mw05::address::function::ConstructPVehicleAttributes,
        mw05::abi::CarModelAttributes::ConstructPvehicleSignature
    ) && MatchesModelSignature(mw05::address::function::AttributeGet, mw05::abi::CarModelAttributes::GetAttributeSignature) &&
    MatchesModelSignature(
        mw05::address::function::DestroyAttributeInstance,
        mw05::abi::CarModelAttributes::DestroyAttributeSignature
    ) && MatchesModelSignature(
        mw05::address::function::InitializeFECarRecord,
        mw05::abi::CarModelAttributes::InitializeCarTypeSignature
    );
    return available;
}

bool CarModelAttributes::Resolve(const char* lower, std::uint32_t& frontendKey, std::uint32_t& pvehicleKey)
{
    if (!lower || !IsAvailable())
    {
        return false;
    }
    pvehicleKey = HashName(lower);
    if (!AttributeCollectionView::Find(mw05::car_model_attribute::PvehicleClass, pvehicleKey).IsValid())
    {
        return false;
    }
    PVehicleAttributes attributes(pvehicleKey);
    const auto* reference = attributes.GetInstance().Get(mw05::car_model_attribute::FrontendReference, 0);
    if (!GameMemory::IsReadable(reference, 12) || !reference[0] || !reference[1] || !AttributeCollectionView::Find(
            reference[0],
            reference[1]
        ).IsValid())
    {
        return false;
    }
    frontendKey = reference[1];
    return true;
}

bool CarModelAttributes::CanLoad(std::uint32_t frontendKey, std::uint32_t pvehicleKey)
{
    if (!IsAvailable() || !AttributeCollectionView::Find(mw05::car_model_attribute::PvehicleClass, pvehicleKey).
        IsValid())
        return false;
    PVehicleAttributes attributes(pvehicleKey);
    const auto* reference = attributes.GetInstance().Get(mw05::car_model_attribute::FrontendReference, 0);
    std::uint32_t model = 0;
    int carType = 0;
    return GameMemory::IsReadable(reference, 12) && reference[0] && frontendKey &&
           AttributeCollectionView::Find(reference[0], frontendKey).IsValid() && attributes.ReadModelNameHash(model) &&
           CarTypeDatabaseView::Find(model, carType);
}

std::uint32_t CarModelAttributes::HashName(const char* name)
{
    using Hash = std::uint32_t(NFSMOD_CDECL*)(const char*);
    return GameMemory::GetRebasedFunction<Hash>(mw05::address::function::BuildStringHash)(name);
}
} // namespace cpa::nfs
