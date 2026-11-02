#pragma once
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct Pursuit final
{
    // 41954C..419560: an explicit native request yields token 4. AICopManager
    // consumes it at 43EBEF..43EC35; this is not a promised vehicle count.
    static constexpr int EquipmentRoadblockRequest = 4;
    static constexpr std::uintptr_t ManagerRoadblockRequestCall = 0x0043EBEBu;
    static constexpr std::uint8_t ManagerRoadblockRequestSignature[] = {
        0x8B, 0x06, 0x8B, 0xCE, 0xFF, 0x90, 0x84, 0, 0, 0
    };
    static constexpr std::uintptr_t ManagerRoadblockPlacementCall = 0x0043EC35u;
    static constexpr std::uint8_t ManagerRoadblockPlacementSignature[] = {0xE8, 0xF6, 0xF0, 0xFF, 0xFF};
    // The call above targets this thiscall(4 args). Both prologue instructions
    // are complete and contain no relative operands, so they can be copied to
    // a detour trampoline. ICopMgr slot 1 uses the same manager at primary+54.
    static constexpr std::uintptr_t ManagerPlaceRoadblock = 0x0043DD30u;
    static constexpr std::uint8_t ManagerPlaceRoadblockSignature[] = {0x6A, 0xFF, 0x68, 0x16, 0x95, 0x86, 0x00};
    static constexpr std::uintptr_t VehicleSpawningEnabled = 0x00410E20u;
    static constexpr std::uint8_t VehicleSpawningEnabledSignature[] = {0x8A, 0x41, 0x60, 0x84, 0xC0};
    // The cleanup branch removes the vehicle from its pursuit, unspawns its AI,
    // and then publishes a SoundAI event. Intercept before all of those steps.
    static constexpr std::uintptr_t ManagerCopCleanupBranch = 0x0043189Eu;
    static constexpr std::uint8_t ManagerCopCleanupSignature[] = {
        0x56, 0x8B, 0xCD, 0xE8, 0xAA, 0x4B, 0xFD, 0xFF
    };
    static constexpr std::uintptr_t ManagerCopCleanupContinue = 0x004318A6u;
    static constexpr std::uintptr_t ManagerCopCleanupSkip = 0x00431905u;
    static constexpr std::uintptr_t ManagerRemoveCop = 0x00406450u;
    static constexpr std::uint8_t ManagerRemoveCopSignature[] = {0x55, 0x56, 0x8B, 0x74, 0x24, 0x0C};
    static constexpr std::uintptr_t ManagerDespawnGateReturn = 0x00431851u;
    static constexpr std::uintptr_t RequestPendingRead = 0x0041954Cu;
    static constexpr std::uint8_t RequestPendingReadSignature[] = {0x8A, 0x9E, 0x90, 1, 0, 0};
    // Local speed.exe SHA256 (2026-10-13):
    // 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968
    static constexpr std::uintptr_t RoadblockGetter = 0x00433980u;
    static constexpr std::uintptr_t RoadblockPendingGetter = 0x00433B80u;
    static constexpr std::uintptr_t RoadblockCountGetter = 0x00433AD0u;
    static constexpr std::uint8_t RoadblockSignature[] = {0x8B, 0x81, 0x84, 0, 0, 0, 0xC3};
    static constexpr std::uint8_t RoadblockPendingSignature[] = {0x8A, 0x81, 0x90, 1, 0, 0, 0xC3};
    static constexpr std::uint8_t RoadblockCountSignature[] = {0x8B, 0x81, 0x58, 1, 0, 0, 0xC3};

    static constexpr std::uint8_t FormationTypeSignature[] = {0x8B, 0x81, 0xC0, 0, 0, 0, 0xC3};
    static constexpr std::uint8_t CollapseActiveSignature[] = {0x8A, 0x81, 0xB8, 0, 0, 0, 0xC3};
};
} // namespace NFSMWSDK::MW05::abi
