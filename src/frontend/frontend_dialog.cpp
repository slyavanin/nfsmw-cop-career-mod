#include "frontend/frontend_dialog.hpp"
#include "platform/mw05/frontend_dialog.hpp"
#include "platform/mw05/constants.hpp"

#include <windows.h>
#include <cstdint>
#include <string>

#include "frontend/feng_package.hpp"
#include <cstring>

#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/executable_profile.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
using FrontendDialog = game::mw05::FrontendDialog;

namespace
{
// 0x00598970 is the direct-text ONE-button wrapper (seven fixed args).
// 0x00598BB0 always builds two buttons; its arguments are not style hashes.
constexpr std::uint32_t kOkButtonLanguageHash = FrontendDialog::OkLanguage;
// 0x0059842B selects Dialog.fng in frontend and InGameDialog.fng in-game
// when the override is empty. A dialog request ID is allocated even when an
// explicit package cannot be opened, so it does not prove screen visibility.
constexpr char kDialogPackage[] = "";
// Native dialog descriptor is copied before the asynchronous FNG startup.
// Keep our literal until that package is ready; clear its localization binding.
constexpr std::uintptr_t kCurrentDialogRequest = FrontendDialog::CurrentRequest;
constexpr std::uint32_t kDialogBody = FrontendDialog::Body; // UIDialog::Refresh, 0x58F734/0x58F753.

using TCreateDirectGenericDialog = std::uint32_t(CPA_CDECL*)(
    const char* szOwnerPackage,
    const char* szDialogPackage,
    std::uint32_t nDialogType,
    std::uint32_t nButtonLanguageHash,
    std::uint32_t nButtonResponse,
    std::uint32_t nDismissResponse,
    const char* szFormat,
    ...
);

TCreateDirectGenericDialog ResolveFactory()
{
    const auto pFactory = reinterpret_cast<const std::uint8_t*>(GameMemory::Rebase(
        game::address::function::CreateDirectGenericDialog
    ));
    if (!GameMemory::IsExecutableAddress(pFactory) || !GameMemory::IsReadable(
            pFactory,
            sizeof(profile::kExpectedDirectGenericDialogPrologue)
        ) || std::memcmp(
            pFactory,
            profile::kExpectedDirectGenericDialogPrologue,
            sizeof(profile::kExpectedDirectGenericDialogPrologue)
        ) != 0)
    {
        return nullptr;
    }
    return reinterpret_cast<TCreateDirectGenericDialog>(const_cast<std::uint8_t*>(pFactory));
}
} // namespace

bool CFrontendDialog::IsSupported()
{
    return ResolveFactory() != nullptr;
}

void CFrontendDialog::OnPackageReady(const char* packageName)
{
    if (!m_pendingRequest || !packageName || (lstrcmpiA(packageName, "Dialog.fng") && lstrcmpiA(
                                                  packageName,
                                                  "InGameDialog.fng"
                                              )))
    {
        return;
    }
    const auto* current = reinterpret_cast<const std::uint32_t*>(GameMemory::Rebase(kCurrentDialogRequest));
    if (GameMemory::IsReadable(current) && *current == m_pendingRequest)
    {
        CFEngPackage package(packageName);
        package.SetLiteralTextNode(kDialogBody, m_pendingText.c_str());
    }
    m_pendingRequest = 0;
    m_pendingText.clear();
}

CFrontendDialog::DialogRequest CFrontendDialog::RequestOkDialog(const char* szOwnerPackage, const char* szText)
{
    if (!szOwnerPackage || !*szOwnerPackage || !szText || !*szText)
    {
        return {};
    }
    const auto createDialog = ResolveFactory();
    if (!createDialog)
    {
        return {};
    }

    return RememberDialog(
        createDialog(
            szOwnerPackage,
            kDialogPackage,
            1u,
            kOkButtonLanguageHash,
            DismissedMessage,
            DismissedMessage,
            "%s",
            szText
        ),
        szText
    );
}

CFrontendDialog::DialogRequest CFrontendDialog::RequestYesNoDialog(
    const char* ownerPackage,
    const char* text,
    std::uint32_t yesResponse,
    std::uint32_t noResponse
)
{
    if (!ownerPackage || !*ownerPackage || !text || !*text)
    {
        return {};
    }
    const auto* code = reinterpret_cast<const std::uint8_t*>(GameMemory::Rebase(
        game::address::function::CreateYesNoDialog
    ));

    if (!GameMemory::IsExecutableAddress(code) || !GameMemory::IsReadable(
            code,
            sizeof(FrontendDialog::CreateYesNoDialogSignature)
        ) || std::memcmp(
            code,
            FrontendDialog::CreateYesNoDialogSignature,
            sizeof(FrontendDialog::CreateYesNoDialogSignature)
        ))
    {
        return {};
    }
    // Direct-text equivalent of the stock 0x007C1AE5 two-button call.
    // Last fixed integer is the initially selected button (No).
    using Create = std::uint32_t(CPA_CDECL*)(
        const char*,
        const char*,
        std::uint32_t,
        std::uint32_t,
        std::uint32_t,
        std::uint32_t,
        std::uint32_t,
        std::uint32_t,
        std::uint32_t,
        const char*,
        ...
    );
    return RememberDialog(
        reinterpret_cast<Create>(const_cast<std::uint8_t*>(code))(
            ownerPackage,
            "",
            1u,
            game::dialog::YesLanguageHash,
            game::dialog::NoLanguageHash,
            yesResponse,
            noResponse,
            noResponse,
            1u,
            "%s",
            text
        ),
        text
    );
}

CFrontendDialog::DialogRequest CFrontendDialog::RememberDialog(std::uint32_t request, const char* text)
{
    m_pendingRequest = request;
    m_pendingText = request ? text : "";
    return {request};
}
} // namespace cpa::nfs
