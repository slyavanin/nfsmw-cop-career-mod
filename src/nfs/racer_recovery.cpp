#include "nfs/racer_recovery.hpp"

#include "core/calling_conventions.hpp"
#include "core/code_patch.hpp"
#include "core/game_memory.hpp"
#include "game/game.hpp"
#include "pursuit/targeting_component.hpp"

#include <array>
#include <cstdint>
#include <cstring>

namespace cpa::nfs
{
namespace
{
// speed.exe SHA256 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
// AIPursuit::OnTask resolves IRBVehicle through 40E6C0, then calls slot 5
// at 444477. Only FromManualReset (1) enters the stock recovery branch.
// FromReset (2) is the automatic AI reset; control/physics switches are not resets.
constexpr std::uintptr_t kRecoveryQuery = 0x00444477u;
constexpr std::uintptr_t kRecoveryMultiplier = 0x004444D0u;
constexpr std::uintptr_t kRigidVehicleHandle = 0x004039E0u;
constexpr std::size_t kGetInvulnerabilitySlot = 5;
constexpr int kManualReset = 1;
constexpr int kAutomaticReset = 2;
constexpr float kStockMultiplier = 4.0f;
// Native increment is dt * .25; the terminal threshold is 5.0.
constexpr float kOneSecondMultiplier = 20.0f;

// Consumed synchronously by the same main-thread OnTask invocation after
// this getter returns. Every query resets it, including ordinary player races.
float recoveryMultiplier = kStockMultiplier;

int CPA_FASTCALL RecoveryForArrest(void* rigidVehicle, void*)
{
    recoveryMultiplier = kStockMultiplier;
    using Getter = int(CPA_THISCALL*)(void*);
    const auto getter = GameMemory::ExecutableVirtualFunction<Getter>(rigidVehicle, kGetInvulnerabilitySlot);
    if (!getter) return 0;
    const int state = getter(rigidVehicle);
    if ((state != kManualReset && state != kAutomaticReset) ||
        !g_pGame->pPursuit->PoliceRuntimeHooksActive()) return state;

    const auto player = g_pGame->pPlayer->GetSimable().GetNativeObject();
    auto& pursuit = g_pGame->pPursuit->Pursuit();
    for (int i = 0; i < pursuit.TargetCount(); ++i)
    {
        const auto& target = pursuit.GetTargets()[i];
        if (!target.simable || target.simable == player || target.arrestedInFreeRoam ||
            !g_pGame->pPursuit->pTargeting->IsCurrentWorldTarget(target)) continue;
        const auto vehicle = g_pGame->pVehicles->GetVehicle(target.vehicle);
        if (!vehicle.IsActive() || vehicle.IsDestroyed() || vehicle.IsPoliceVehicle()) continue;
        if (vehicle.FindInterface(kRigidVehicleHandle) != rigidVehicle) continue;

        recoveryMultiplier = kOneSecondMultiplier;
        // Change only this pursuit calculation's return value. The physical
        // invulnerability type and duration, rendering and collisions stay native.
        return kManualReset;
    }
    return state;
}
}

bool RacerRecovery::Install()
{
    static bool installed = false;
    if (installed) return true;
    constexpr std::uint8_t query[] = {0x8B, 0x11, 0xFF, 0x52, 0x14};
    constexpr std::uint8_t branch[] = {0x83, 0xF8, 0x01, 0x75, 0x02, 0x8A, 0xD8};
    constexpr std::uint8_t multiply[] = {0xD8, 0x0D, 0x98, 0x0E, 0x89, 0x00};
    constexpr std::uint8_t baseRate[] = {0x00, 0x00, 0x80, 0x3E}; // .25
    constexpr std::uint8_t threshold[] = {0x00, 0x00, 0xA0, 0x40}; // 5
    const auto matchesData = [](std::uintptr_t address, const std::uint8_t* bytes, std::size_t size)
    {
        const auto* data = reinterpret_cast<const void*>(GameMemory::Rebase(address));
        return GameMemory::IsReadable(data, size) && std::memcmp(data, bytes, size) == 0;
    };
    if (!GameMemory::MatchesCode(kRecoveryQuery, query) ||
        !GameMemory::MatchesCode(kRecoveryQuery + sizeof(query), branch) ||
        !GameMemory::MatchesCode(kRecoveryMultiplier, multiply) ||
        !matchesData(0x008910F0u, baseRate, sizeof(baseRate)) ||
        !matchesData(0x00890DA4u, threshold, sizeof(threshold))) return false;

    std::array<std::uint8_t, sizeof(multiply)> replacement{0xD8, 0x0D};
    const auto coefficient = reinterpret_cast<std::uintptr_t>(&recoveryMultiplier);
    static_assert(sizeof(coefficient) == 4, "Recovery hook requires PE32");
    std::memcpy(replacement.data() + 2, &coefficient, sizeof(coefficient));
    if (!CodePatcher::Patch(kRecoveryMultiplier, multiply, replacement.data(), replacement.size(), false))
        return false;

    std::array<std::uint8_t, sizeof(query)> call{0xE8};
    const auto displacement = static_cast<std::int32_t>(
        reinterpret_cast<std::uintptr_t>(&RecoveryForArrest) - GameMemory::Rebase(kRecoveryQuery) - call.size());
    std::memcpy(call.data() + 1, &displacement, sizeof(displacement));
    if (!CodePatcher::Patch(kRecoveryQuery, query, call.data(), call.size(), false))
    {
        // No callback became reachable; the coefficient is still the stock 4.
        CodePatcher::Patch(kRecoveryMultiplier, multiply, replacement.data(), sizeof(multiply), true);
        return false;
    }
    installed = true;
    return true;
}
}
