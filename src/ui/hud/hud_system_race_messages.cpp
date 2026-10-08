#include "ui/hud/hud_system.hpp"
#include "race/race_state.hpp"

#include <limits>

namespace cpa::runtime
{
bool CHudSystem::ShowBossOperationBriefing(CHudWidgetArray& hud)
{
    return hud.GetGenericMessage().RequestLocalized(
        "ARREST THE SUSPECT BEFORE THE FINISH LINE.",
        L"Задержите подозреваемого до финиша.",
        1
    );
}

bool CHudSystem::ShowBossOperationResult(CHudWidgetArray& hud, BossOperationResult result)
{
    const char* english = "SUSPECT IN CUSTODY. OPERATION COMPLETE.";
    const wchar_t* russian = L"Подозреваемый задержан. Операция завершена.";
    switch (result)
    {
    case BossOperationResult::Escaped:
        english = "SUSPECT EVADED. OPERATION FAILED.";
        russian = L"Подозреваемый скрылся. Операция провалена.";
        break;
    case BossOperationResult::UnitDisabled:
        english = "PATROL VEHICLE DISABLED. OPERATION FAILED.";
        russian = L"Патрульный автомобиль выведен из строя. Операция провалена.";
        break;
    default:
        break;
    }
    return hud.GetGenericMessage().RequestLocalized(english, russian, std::numeric_limits<int>::max());
}

bool CHudSystem::ShowPoliceRaceDefeat(CHudWidgetArray& hud)
{
    return hud.GetGenericMessage().RequestPoliceRaceDefeat();
}
} // namespace cpa::runtime
