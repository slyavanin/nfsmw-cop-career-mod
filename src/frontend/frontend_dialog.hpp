#pragma once

#include "frontend/frontend_listener.hpp"

#include <cstdint>
#include <string>

namespace cpa::nfs
{
// Main-thread adapter for the game's native one-button dialog factory. The native
// screen owns its package, input capture, OK action and dismissal animation.
class CFrontendDialog final : public IFrontendListener
{
public:
    // bStringHash("CPA_DIALOG_DISMISSED"): no stock menu action is bound to it.
    static constexpr std::uint32_t DismissedMessage = 0x5295F506u;
    bool IsSupported();
    void OnPackageReady(const char* packageName);

    void OnFrontendPackageReady(const char* name) override
    {
        OnPackageReady(name);
    }

    bool ShowOk(const char* szOwnerPackage, const char* szText);
    bool ShowYesNo(const char* ownerPackage, const char* text, std::uint32_t yesResponse, std::uint32_t noResponse);

private:
    bool RememberDialog(std::uint32_t request, const char* text);
    // Keep literal text alive until the asynchronous FNG startup consumes it.
    std::string m_pendingText;
    std::uint32_t m_pendingRequest = 0;
};
} // namespace cpa::nfs
