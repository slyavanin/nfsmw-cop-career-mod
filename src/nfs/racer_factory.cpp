#include "nfs/racer_factory.hpp"
#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/native.hpp"
#include <cmath>

namespace cpa::nfs
{
namespace
{
// Installed PE32 SHA256 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
constexpr std::uintptr_t kConstructVehicle = 0x689820;
constexpr std::uintptr_t kInitVehicleParamType = 0x4040F0;

template <typename Function>
Function Native(std::uintptr_t address)
{
    return GameMemory::RebasedFunction<Function>(address);
}

bool Supported()
{
    struct Signature
    {
        std::uintptr_t address;
        std::uint8_t bytes[16];
    };
    static constexpr Signature signatures[] = {
        {kConstructVehicle, {0x64, 0xa1, 0, 0, 0, 0, 0x6a, 0xff, 0x68, 0x7c, 0xbd, 0x87, 0, 0x50, 0x64, 0x89}},
        {kInitVehicleParamType, {0x64, 0xa1, 0, 0, 0, 0, 0x8a, 0x0d, 0xfc, 0xd8, 0x90, 0, 0x6a, 0xff, 0x68, 0xee}},
    };
    for (const auto& signature : signatures)
    {
        if (!GameMemory::MatchesCode(signature.address, signature.bytes))
        {
            return false;
        }
    }
    return true;
}

struct SimParam
{
    std::uint32_t type = 0;
    std::uint32_t name = game::vehicle_parameter::Name;
    void* data = nullptr;
    std::uint32_t padding = 0;
};

struct VehicleParams
{
    SimParam base{};
    int driverClass = game::vehicle_parameter::RacerDriverClass;
    std::uint32_t key = 0;
    const Vector3* direction = nullptr;
    const Vector3* position = nullptr;
    native::FECustomizationRecord* customization = nullptr;
    void* cache = nullptr;
    const VehiclePerformance* performance = nullptr;
    std::uint32_t flags = game::vehicle_parameter::SnapToGroundAndCalculatePerformance;
    // SnapToGround | CalcPerformance; NOT
    // pre-spooled.
};

static_assert(sizeof(SimParam) == game::layout::SimParamSize);
static_assert(sizeof(VehicleParams) == game::layout::VehicleParamsSize);
}

bool RacerFactory::IsAvailable()
{
    // ConstructVehicle calls MatchPerformance at 689967 and checks AL. Verify
    // that entry too: a desired rating does not mean an exact installed level.
    static constexpr std::uint8_t matchPerformance[] = {0x6a, 0xff, 0x68, 0x28, 0xae, 0x87, 0x00};
    static const bool available = Supported() && GameMemory::MatchesCode(0x67C310u, matchPerformance);
    return available;
}

RacerCreationResult RacerFactory::Create(
    std::uint32_t key,
    const Vector3& position,
    const Vector3& heading,
    VehicleCustomization& customization,
    const VehiclePerformance& performance, bool useStockSetup
)
{
    RacerCreationResult result;
    if (!IsAvailable())
    {
        result.status = RacerCreationStatus::Unsupported;
        return result;
    }
    const auto finite = [](const Vector3& value)
    {
        return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
    };
    const auto validRating = [](float value)
    {
        return std::isfinite(value) && value >= 0.0f && value <= 1.0f;
    };
    if (!key || (!useStockSetup && (customization.ModelKey() != key || !customization.GetNativeObject())) || !finite(position) || !
        finite(heading) || heading.x * heading.x + heading.y * heading.y + heading.z * heading.z < 0.001f || !
        validRating(performance.topSpeed) || !validRating(performance.handling) || !validRating(
            performance.acceleration
        ))
    {
        return result;
    }
    VehicleParams params{};
    params.base.data = &params;
    params.key = key;
    params.position = &position;
    params.direction = &heading;
    // ConstructVehicle 6898D8..68995D resolves the model's default ride when
    // customization is null; 68995D skips MatchPerformance when it is null.
    params.customization = useStockSetup ? nullptr : customization.GetNativeObject();
    params.performance = useStockSetup ? nullptr : &performance;
    Native<void(CPA_CDECL*)(void*)>(kInitVehicleParamType)(&params);
    result.simable = ISimableView(Native<native::ISimable*(CPA_CDECL*)(SimParam)>(kConstructVehicle)(params.base));
    result.status = result.simable.IsValid() && result.simable.GetVehicle().IsValid()
                        ? RacerCreationStatus::Created
                        : RacerCreationStatus::NativeFailure;
    return result;
}
}
