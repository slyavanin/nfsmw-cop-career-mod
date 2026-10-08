#pragma once
#include "platform/mw05/types.hpp"

namespace cpa
{
// Optional, borrowed helicopter AI capability of a vehicle, not its physics owner.
class CHelicopter final
{
public:
    CHelicopter() = default;
    explicit CHelicopter(native::IAIHelicopter* helicopter) : m_pHelicopter(helicopter) {}
    bool IsValid() const { return m_pHelicopter != nullptr; }

    // Preserve the target's profile when present. A null result lets each native
    // caller choose its existing fallback; this never removes IPerpetrator.
    static native::Attrib::Gen::pursuitlevels* ResolveTargetLevelProfile(native::IPerpetrator* target);

private:
    native::IAIHelicopter* m_pHelicopter = nullptr;
};
}
