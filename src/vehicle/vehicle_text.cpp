#include "vehicle/vehicle_text.hpp"
#include "game/game.hpp"
#include "ui/language/language.hpp"

namespace cpa::nfs
{
const char* GetVehicleDisplayName(const CVehicle& vehicle)
{
    return vehicle.GetDisplayName([](std::uint32_t hash) { return g_pGame->pUI->pLanguage->FindNativeText(hash); });
}
} // namespace cpa::nfs
