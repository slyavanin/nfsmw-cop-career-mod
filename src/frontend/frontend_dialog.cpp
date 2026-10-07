#include "game/game.hpp"
#include "platform/mw05/menu_functions.hpp"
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
// Native dialog descriptor is copied before the asynchronous FNG startup.
// Keep our literal until that package is ready; clear its localization binding.
constexpr std::uintptr_t kCurrentDialogRequest = FrontendDialog::CurrentRequest;
constexpr std::uint32_t kDialogBody = FrontendDialog::Body; // UIDialog::Refresh, 0x58F734/0x58F753.

auto ResolveFactory() -> decltype(mw05::menu_functions::CreateOkDialog.Get())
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
    return mw05::menu_functions::CreateOkDialog.Get();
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
        g_pGame->pHUD->CreateOkDialog(szOwnerPackage, szText, DismissedMessage),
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
    return RememberDialog(
        g_pGame->pHUD->CreateYesNoDialog(ownerPackage, text, yesResponse, noResponse),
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
