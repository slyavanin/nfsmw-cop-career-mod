#include "nfs/frontend_dialog.hpp"

#include <cstdint>
#include <cstring>

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/executable_profile.hpp"
#include "nfs/game_memory.hpp"

namespace cpa::nfs
{
namespace
{

// 0x00598970 is the direct-text ONE-button wrapper (seven fixed args).
// 0x00598BB0 always builds two buttons; its arguments are not style hashes.
constexpr std::uint32_t kOkButtonLanguageHash = 0x417B2601u;
// 0x0059842B selects Dialog.fng in frontend and InGameDialog.fng in-game
// when the override is empty. A dialog request ID is allocated even when an
// explicit package cannot be opened, so it does not prove screen visibility.
constexpr char kDialogPackage[] = "";

using TCreateDirectGenericDialog = std::uint32_t(CPA_CDECL*)(
    const char* szOwnerPackage,
    const char* szDialogPackage,
    std::uint32_t nDialogType,
    std::uint32_t nButtonLanguageHash,
    std::uint32_t nButtonResponse,
    std::uint32_t nDismissResponse,
    const char* szFormat,
    ...);

TCreateDirectGenericDialog ResolveFactory()
{
    const auto pFactory = reinterpret_cast<const std::uint8_t*>(
        GameMemory::Rebase(
            game::address::function::CreateDirectGenericDialog));
    if (!GameMemory::IsExecutableAddress(pFactory) ||
        !GameMemory::IsReadable(
            pFactory,
            sizeof(profile::kExpectedDirectGenericDialogPrologue)) ||
        std::memcmp(
            pFactory,
            profile::kExpectedDirectGenericDialogPrologue,
            sizeof(profile::kExpectedDirectGenericDialogPrologue)) != 0)
    {
        return nullptr;
    }
    return reinterpret_cast<TCreateDirectGenericDialog>(
        const_cast<std::uint8_t*>(pFactory));
}

} // namespace

bool CFrontendDialog::IsSupported()
{
    return ResolveFactory() != nullptr;
}

bool CFrontendDialog::ShowOk(
    const char* szOwnerPackage,
    const char* szText)
{
    if (!szOwnerPackage || !*szOwnerPackage ||
        !szText || !*szText)
    {
        return false;
    }
    const auto createDialog = ResolveFactory();
    if (!createDialog) return false;

    return createDialog(
               szOwnerPackage,
               kDialogPackage,
               1u,
               kOkButtonLanguageHash,
               DismissedMessage,
               DismissedMessage,
               "%s",
               szText) != 0u;
}

} // namespace cpa::nfs
