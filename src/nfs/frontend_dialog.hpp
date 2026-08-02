#pragma once

namespace cpa::nfs
{

// Main-thread adapter for the game's GenericDialog_MED factory. The native
// screen owns its package, input capture, OK action and dismissal animation.
class CFrontendDialog final
{
public:
    static bool IsSupported();
    static bool ShowOk(
        const char* szOwnerPackage,
        const char* szText);
};

} // namespace cpa::nfs
