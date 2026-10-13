#include "vehicle/helicopter/helicopter.hpp"
#include "platform/logger.hpp"
#include "game/game_hook_installer.hpp"
#include "platform/mw05/helicopter_hooks.hpp"
#include "platform/mw05/addresses.hpp"
#include "platform/code_patch.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include <array>
#include <cstring>

namespace cpa::hooks
{
namespace
{
native::Attrib::Gen::pursuitlevels* CPA_FASTCALL ResolveHelicopterTargetLevelProfile(
    native::IPerpetrator* perpetrator,
    void*
)
{
    // A helicopter may observe a police/civilian object or a detached target.
    // A live helicopter pursuit does not imply that this object has IPerpetrator.
    return CHelicopter::ResolveTargetLevelProfile(perpetrator);
}
}

bool GameHookInstaller::InstallHelicopterPerpetratorGuard()
{
    bool& installed = m_hooks.m_bHelicopterPerpetratorGuardInstalled;
    if (installed)
    {
        return true;
    }
    constexpr auto address = game::address::callsite::HelicopterTargetLevelProfile;
    // mov eax,[esi]; mov ecx,esi; call [eax+10h]. Replace all three whole
    // instructions with mov ecx,esi; call fastcall(perp, unused). Both calls
    // have no stack arguments and return the profile in EAX. The existing
    // null-result branch at 41713E selects the native 250-unit default range.

    if (!GameMemory::MatchesCode(
        address + sizeof(game::mw05::HelicopterHooks::HelicopterTargetLevelProfileSignature),
        game::mw05::HelicopterHooks::HelicopterTargetLevelContinuationSignature
    ))
    {
        NFSLogWarning("helicopter visibility guard: unsupported native continuation");
        return false;
    }
    std::array<std::uint8_t, sizeof(game::mw05::HelicopterHooks::HelicopterTargetLevelProfileSignature)> replacement{
        0x8B,
        0xCE,
        0xE8
    };
    const auto displacement = static_cast<std::int32_t>(
        reinterpret_cast<std::uintptr_t>(&ResolveHelicopterTargetLevelProfile) - GameMemory::Rebase(address) - replacement.
        size());
    std::memcpy(replacement.data() + 3, &displacement, sizeof(displacement));
    installed = CodePatcher::Patch(
        address,
        game::mw05::HelicopterHooks::HelicopterTargetLevelProfileSignature,
        replacement.data(),
        replacement.size(),
        false
    );
    NFSLogDebug(
        installed
            ? "helicopter visibility guard installed: absent perpetrator uses native default range"
            : "helicopter visibility guard installation failed"
    );
    return installed;
}

bool GameHookInstaller::InstallHelicopterPursuitProfileGuard()
{
    bool& installed = m_hooks.m_bHelicopterPursuitProfileGuardInstalled;
    if (installed)
    {
        return true;
    }
    constexpr auto address = game::address::callsite::HelicopterPursuitLevelProfile;
    // 412F6A resolves IPerpetrator, but the native call dereferences even a
    // null result (also explicitly produced at 412F71). The police player
    // has no perpetrator. Preserve the existing null-profile exit at 412F7C.
    // mov edx,[eax]; mov ecx,eax; call [edx+10h] -> mov ecx,eax; call guard.

    if (!GameMemory::MatchesCode(
        address + sizeof(game::mw05::HelicopterHooks::HelicopterPursuitLevelProfileSignature),
        game::mw05::HelicopterHooks::HelicopterPursuitLevelContinuationSignature
    ))
    {
        NFSLogWarning("helicopter pursuit profile guard: unsupported native continuation");
        return false;
    }
    std::array<std::uint8_t, sizeof(game::mw05::HelicopterHooks::HelicopterPursuitLevelProfileSignature)> replacement{
        0x8B,
        0xC8,
        0xE8
    };
    const auto displacement = static_cast<std::int32_t>(
        reinterpret_cast<std::uintptr_t>(&ResolveHelicopterTargetLevelProfile) - GameMemory::Rebase(address) - replacement.
        size());
    std::memcpy(replacement.data() + 3, &displacement, sizeof(displacement));
    installed = CodePatcher::Patch(
        address,
        game::mw05::HelicopterHooks::HelicopterPursuitLevelProfileSignature,
        replacement.data(),
        replacement.size(),
        false
    );
    NFSLogDebug(
        installed
            ? "helicopter pursuit profile guard installed: absent perpetrator uses native skip"
            : "helicopter pursuit profile guard installation failed"
    );
    return installed;
}

bool GameHookInstaller::InstallHelicopterTargetGuards()
{
    return InstallHelicopterPerpetratorGuard() && InstallHelicopterPursuitProfileGuard();
}
} // namespace cpa::hooks
