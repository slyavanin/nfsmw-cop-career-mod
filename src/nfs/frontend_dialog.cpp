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

// Recovered from the stock one-button call sites at 0x00531E2A,
// 0x0053A222, 0x005461A3 and 0x0054A4E9. The hashes describe the MED dialog
// skin, its single OK option and the STATUS_OK response routed to its owner.
constexpr std::uint32_t kDialogStyleHash = 0x70E01038u;
constexpr std::uint32_t kDialogLayoutHash = 0x417B25E4u;
constexpr std::uint32_t kOwnerAcceptMessageHash = 0xD05FC3A3u;
constexpr std::uint32_t kOkButtonLanguageHash = 0x34DC1BCFu;
constexpr char kEmptyTitle[] = "";

using TCreateDirectGenericDialog = void*(CPA_CDECL*)(
    const char* szOwnerPackage,
    const char* szTitle,
    std::uint32_t nButtonCount,
    std::uint32_t nStyleHash,
    std::uint32_t nLayoutHash,
    std::uint32_t nOwnerAcceptMessageHash,
    std::uint32_t nPrimaryButtonLanguageHash,
    std::uint32_t nSecondaryButtonLanguageHash,
    std::uint32_t bModal,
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
               kEmptyTitle,
               1u,
               kDialogStyleHash,
               kDialogLayoutHash,
               kOwnerAcceptMessageHash,
               kOkButtonLanguageHash,
               kOkButtonLanguageHash,
               1u,
               "%s",
               szText) != nullptr;
}

} // namespace cpa::nfs
