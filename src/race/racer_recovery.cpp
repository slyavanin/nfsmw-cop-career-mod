#include "physics/rigid_vehicle.hpp"
#include "race/racer_recovery.hpp"
#include "platform/mw05/racer_recovery.hpp"

#include "platform/calling_conventions.hpp"
#include "platform/code_patch.hpp"
#include "platform/game_memory.hpp"
#include "game/game.hpp"
#include "pursuit/targeting_component.hpp"

#include <array>
#include <cstdint>
#include <cstring>

namespace cpa::nfs
{
namespace
{
using Profile = game::mw05::RacerRecovery;
// speed.exe SHA256 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
// AIPursuit::OnTask resolves IRBVehicle through 40E6C0, then calls slot 5
// at 444477. Only FromManualReset (1) enters the stock recovery branch.
// FromReset (2) is the automatic AI reset; control/physics switches are not resets.
constexpr int kManualReset = 1;
constexpr int kAutomaticReset = 2;
constexpr float kStockMultiplier = 4.0f;
// Native increment is dt * .25; the terminal threshold is 5.0.
constexpr float kOneSecondMultiplier = 20.0f;

// Consumed synchronously by the same main-thread OnTask invocation after
// this getter returns. Every query resets it, including ordinary player races.
float recoveryMultiplier = kStockMultiplier;

int CPA_FASTCALL GetRecoveryForArrest(native::IRigidVehicle* rigidVehicle, void*)
{
    recoveryMultiplier = kStockMultiplier;
    int state = 0;
    if (!IRigidVehicleView(rigidVehicle).ReadInvulnerability(state))
    {
        return 0;
    }
    if ((state != kManualReset && state != kAutomaticReset) || !g_pGame->pPursuit->ArePoliceRuntimeHooksActive())
    {
        return state;
    }

    const auto player = g_pGame->pPlayer->GetSimable().GetNativeObject();
    const auto& targets = g_pGame->pPursuit->pTargeting->GetTargets();
    for (int i = 0; i < targets.GetTargetCount(); ++i)
    {
        const auto& target = targets.GetTargets()[i];
        if (!target.vehicle.GetNativeSimable() || target.vehicle.GetNativeSimable() == player || target.arrestedInFreeRoam || !g_pGame->pPursuit->pTargeting->
            IsCurrentWorldTarget(target))
        {
            continue;
        }
        const auto& vehicle = target.vehicle;
        if (!vehicle.IsActive() || vehicle.IsDestroyed() || vehicle.IsPoliceVehicle())
        {
            continue;
        }
        if (IRigidVehicleView::Find(nfs::IVehicleView(vehicle.GetNativeVehicle())).GetNativeObject() != rigidVehicle)
        {
            continue;
        }

        recoveryMultiplier = kOneSecondMultiplier;
        // Change only this pursuit calculation's return value. The physical
        // invulnerability type and duration, rendering and collisions stay native.
        return kManualReset;
    }
    return state;
}
} // namespace

bool RacerRecovery::Install()
{
    static bool installed = false;
    if (installed)
    {
        return true;
    }

    // .25
    // 5
    const auto matchesData = [](std::uintptr_t address, const std::uint8_t* bytes, std::size_t size)
    {
        const auto* data = reinterpret_cast<const void*>(GameMemory::Rebase(address));
        return GameMemory::IsReadable(data, size) && std::memcmp(data, bytes, size) == 0;
    };
    if (!GameMemory::MatchesCode(Profile::RecoveryQuery, Profile::RecoveryQuerySignature) || !GameMemory::MatchesCode(
            Profile::RecoveryQuery + sizeof(Profile::RecoveryQuerySignature),
            Profile::RecoveryBranchSignature
        ) || !GameMemory::MatchesCode(Profile::RecoveryMultiplier, Profile::RecoveryMultiplierSignature) || !
        matchesData(Profile::BaseRate, Profile::BaseRateBytes, sizeof(Profile::BaseRateBytes)) || !matchesData(
            Profile::Threshold,
            Profile::ThresholdBytes,
            sizeof(Profile::ThresholdBytes)
        ))
    {
        return false;
    }

    std::array<std::uint8_t, sizeof(Profile::RecoveryMultiplierSignature)> replacement{0xD8, 0x0D};
    const auto coefficient = reinterpret_cast<std::uintptr_t>(&recoveryMultiplier);
    static_assert(sizeof(coefficient) == 4, "Recovery hook requires PE32");
    std::memcpy(replacement.data() + 2, &coefficient, sizeof(coefficient));
    if (!CodePatcher::Patch(
        Profile::RecoveryMultiplier,
        Profile::RecoveryMultiplierSignature,
        replacement.data(),
        replacement.size(),
        false
    ))
    {
        return false;
    }

    std::array<std::uint8_t, sizeof(Profile::RecoveryQuerySignature)> call{0xE8};
    const auto displacement = static_cast<std::int32_t>(
        reinterpret_cast<std::uintptr_t>(&GetRecoveryForArrest) - GameMemory::Rebase(Profile::RecoveryQuery) - call.
        size());
    std::memcpy(call.data() + 1, &displacement, sizeof(displacement));
    if (!CodePatcher::Patch(Profile::RecoveryQuery, Profile::RecoveryQuerySignature, call.data(), call.size(), false))
    {
        // No callback became reachable; the coefficient is still the stock 4.
        CodePatcher::Patch(
            Profile::RecoveryMultiplier,
            Profile::RecoveryMultiplierSignature,
            replacement.data(),
            sizeof(Profile::RecoveryMultiplierSignature),
            true
        );
        return false;
    }
    installed = true;
    return true;
}
} // namespace cpa::nfs
