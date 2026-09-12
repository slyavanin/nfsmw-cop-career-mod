#pragma once

#include <cstdint>

namespace cpa::nfs
{
// Main-thread adapter for the game's native one-button dialog factory. The native
// screen owns its package, input capture, OK action and dismissal animation.
class CFrontendDialog final
{
public:
    // bStringHash("CPA_DIALOG_DISMISSED"): no stock menu action is bound to it.
    static constexpr std::uint32_t DismissedMessage = 0x5295F506u;
    static bool IsSupported();
    static void OnPackageReady(const char* packageName);
    static bool ShowOk(const char* szOwnerPackage, const char* szText);
    static bool ShowYesNo(
        const char* ownerPackage,
        const char* text,
        std::uint32_t yesResponse,
        std::uint32_t noResponse
    );
};
} // namespace cpa::nfs
