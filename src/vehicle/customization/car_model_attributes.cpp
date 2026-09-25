#include "platform/mw05/car_model_attributes.hpp"
#include "vehicle/customization/car_model_attributes.hpp"
#include "vehicle/customization/pvehicle_attributes.hpp"

#include <array>
#include "vehicle/car_type_database.hpp"
#include <cstring>
#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
namespace
{
template <std::size_t N>
bool ModelSignature(std::uintptr_t address, const std::uint8_t (&expected)[N])
{
    const auto* code = reinterpret_cast<const void*>(GameMemory::Rebase(address));
    return GameMemory::IsExecutableAddress(code) && GameMemory::IsReadable(code, N) && !std::memcmp(code, expected, N);
}
} // namespace

bool CarModelAttributes::IsAvailable()
{
    // Verify once for this loaded executable; none of these entrypoints is patched by this mod.
    static const bool available =
    ModelSignature(game::address::function::BuildStringHash, game::mw05::CarModelAttributes::ModelNameHashSignature) &&
    ModelSignature(
        game::address::function::AttribFindCollection,
        game::mw05::CarModelAttributes::FindCollectionSignature
    ) && ModelSignature(
        game::address::function::ConstructPVehicleAttributes,
        game::mw05::CarModelAttributes::ConstructPvehicleSignature
    ) && ModelSignature(game::address::function::AttributeGet, game::mw05::CarModelAttributes::GetAttributeSignature) &&
    ModelSignature(
        game::address::function::DestroyAttributeInstance,
        game::mw05::CarModelAttributes::DestroyAttributeSignature
    ) && ModelSignature(
        game::address::function::InitializeFECarRecord,
        game::mw05::CarModelAttributes::InitializeCarTypeSignature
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
    if (!AttributeCollectionView::Find(game::car_model_attribute::PvehicleClass, pvehicleKey).IsValid())
    {
        return false;
    }
    PVehicleAttributes attributes(pvehicleKey);
    const auto* reference = attributes.GetInstance().Get(game::car_model_attribute::FrontendReference, 0);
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
    if (!IsAvailable() || !AttributeCollectionView::Find(game::car_model_attribute::PvehicleClass, pvehicleKey).
        IsValid())
        return false;
    PVehicleAttributes attributes(pvehicleKey);
    const auto* reference = attributes.GetInstance().Get(game::car_model_attribute::FrontendReference, 0);
    std::uint32_t model = 0;
    int carType = 0;
    return GameMemory::IsReadable(reference, 12) && reference[0] && frontendKey &&
           AttributeCollectionView::Find(reference[0], frontendKey).IsValid() && attributes.ReadModelNameHash(model) &&
           CarTypeDatabaseView::Find(model, carType);
}

std::uint32_t CarModelAttributes::HashName(const char* name)
{
    using Hash = std::uint32_t(CPA_CDECL*)(const char*);
    return GameMemory::RebasedFunction<Hash>(game::address::function::BuildStringHash)(name);
}
} // namespace cpa::nfs
