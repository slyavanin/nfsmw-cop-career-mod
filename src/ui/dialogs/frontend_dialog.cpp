#include <NFSMODSDK/Game.MW05/Frontend/FEngManager.h>
#include <NFSMODSDK/Game.MW05/Frontend/MenuFunctionsAbi.h>
#include "ui/dialogs/frontend_dialog.hpp"
#include <NFSMODSDK/Game.MW05/Frontend/FrontendDialogAbi.h>
#include <NFSMODSDK/Game.MW05/Constants.h>

#include <windows.h>
#include <cstdint>
#include <string>
#include <utility>

#include <NFSMODSDK/Game.MW05/Frontend/FEngPackage.h>
#include <cstring>

#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/ExecutableProfile.h>
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
using FrontendDialogProfile = mw05::abi::FrontendDialog;

namespace
{
// Native dialog descriptor is copied before the asynchronous FNG startup.
// Keep our literal until that package is ready; clear its localization binding.
constexpr std::uintptr_t kCurrentDialogRequest = FrontendDialogProfile::CurrentRequest;
constexpr std::uint32_t kDialogBody = FrontendDialogProfile::Body; // UIDialog::Refresh, 0x58F734/0x58F753.
// Private mod notification range. Tokens are never reused during the process.
constexpr std::uint32_t ResponseBase = 0xCDA00000u;
constexpr std::uint32_t ResponseLimit = 0x000FFFFFu;

auto ResolveFactory() -> decltype(mw05::abi::menu_functions::CreateOkDialog.Get())
{
    const auto pFactory = reinterpret_cast<const std::uint8_t*>(GameMemory::Rebase(
        mw05::address::function::CreateDirectGenericDialog
    ));
    if (!GameMemory::IsExecutableAddress(pFactory) || !GameMemory::IsReadable(
            pFactory,
            sizeof(mw05::profile::kExpectedDirectGenericDialogPrologue)
        ) || std::memcmp(
            pFactory,
            mw05::profile::kExpectedDirectGenericDialogPrologue,
            sizeof(mw05::profile::kExpectedDirectGenericDialogPrologue)
        ) != 0)
    {
        return nullptr;
    }
    return mw05::abi::menu_functions::CreateOkDialog.Get();
}
} // namespace

bool CFrontendDialog::IsSupported()
{
    return ResolveFactory() != nullptr;
}

bool CFrontendDialog::IsOwnerCurrent() const
{
    return m_pending.owner && FEngManager::Get().FindPackage(
        m_pending.description.ownerPackage.c_str()).GetNativeObject() == m_pending.owner;
}

void CFrontendDialog::Invalidate()
{
    auto callback = std::move(m_pending.description.onInvalidated);
    m_pending = {};
    if (callback) callback();
}

void CFrontendDialog::OnFrontendPackageStarting(const char* name)
{
    if (m_pending.owner && name && !lstrcmpiA(name, m_pending.description.ownerPackage.c_str())) Invalidate();
}

void CFrontendDialog::OnFrontendStartupCompleted()
{
    if (m_pending.owner && !IsOwnerCurrent()) Invalidate();
}

void CFrontendDialog::OnFrontendPackageReady(const char* name)
{
    if (!m_pending.request || !name || (lstrcmpiA(name, "Dialog.fng") && lstrcmpiA(name, "InGameDialog.fng"))) return;
    if (!IsOwnerCurrent()) { Invalidate(); return; }
    const auto* current = reinterpret_cast<const std::uint32_t*>(GameMemory::Rebase(kCurrentDialogRequest));
    if (GameMemory::IsReadable(current) && *current == m_pending.request)
        CFEngPackage(name).SetLiteralTextNode(kDialogBody, m_pending.description.text.c_str());
}

bool CFrontendDialog::Prepare(const DialogDescription& dialog, DialogCallback yes, DialogCallback no)
{
    if (m_pending.owner && !IsOwnerCurrent()) Invalidate();
    if (m_pending.owner || dialog.id.empty() || dialog.ownerPackage.empty() || dialog.text.empty() ||
        m_responseSerial > ResponseLimit - 3) return false;
    const auto owner = FEngManager::Get().FindPackage(dialog.ownerPackage.c_str());
    if (!owner.IsValid()) return false;
    m_pending.description = dialog;
    m_pending.owner = owner.GetNativeObject();
    m_pending.yes = std::move(yes);
    m_pending.no = std::move(no);
    m_pending.yesResponse = ResponseBase + ++m_responseSerial;
    m_pending.noResponse = ResponseBase + ++m_responseSerial;
    m_pending.dismissResponse = ResponseBase + ++m_responseSerial;
    return true;
}

CFrontendDialog::DialogRequest CFrontendDialog::CompleteRequest(std::uint32_t request)
{
    if (!request) { m_pending = {}; return {}; }
    m_pending.request = request;
    return {request};
}

std::uint32_t CFrontendDialog::CreateOkDialog(
    const char* ownerPackage, const char* text, std::uint32_t okResponse, std::uint32_t dismissResponse)
{
    // An empty override selects Dialog.fng or InGameDialog.fng for the current flow.
    // A request ID acknowledges the request, not visibility of the screen.
    return mw05::abi::menu_functions::CreateOkDialog(
        ownerPackage, "", 1u, mw05::abi::FrontendDialog::OkLanguage,
        okResponse, dismissResponse, "%s", text
    );
}

std::uint32_t CFrontendDialog::CreateYesNoDialog(
    const char* ownerPackage, const char* text, std::uint32_t yesResponse, std::uint32_t noResponse, std::uint32_t dismissResponse)
{
    // Direct-text equivalent of stock call 0x007C1AE5; select No initially.
    return mw05::abi::menu_functions::CreateYesNoDialog(
        ownerPackage, "", 1u, mw05::dialog::YesLanguageHash, mw05::dialog::NoLanguageHash,
        yesResponse, noResponse, dismissResponse, 1u, "%s", text
    );
}

CFrontendDialog::DialogRequest CFrontendDialog::ShowOk(const OkDialog& dialog)
{
    if (!dialog.onOk || !dialog.onDismiss || !ResolveFactory() || !Prepare(dialog, dialog.onOk, {})) return {};
    return CompleteRequest(CreateOkDialog(
        m_pending.description.ownerPackage.c_str(), m_pending.description.text.c_str(),
        m_pending.yesResponse, m_pending.dismissResponse));
}

CFrontendDialog::DialogRequest CFrontendDialog::ShowYesNo(const YesNoDialog& dialog)
{
    const auto* code = reinterpret_cast<const std::uint8_t*>(GameMemory::Rebase(
        mw05::address::function::CreateYesNoDialog));
    if (!dialog.onYes || !dialog.onNo || !dialog.onDismiss ||
        !GameMemory::IsExecutableAddress(code) || !GameMemory::MatchesBytes(
            code, FrontendDialogProfile::CreateYesNoDialogSignature) ||
        !Prepare(dialog, dialog.onYes, dialog.onNo)) return {};
    return CompleteRequest(CreateYesNoDialog(
        m_pending.description.ownerPackage.c_str(), m_pending.description.text.c_str(),
        m_pending.yesResponse, m_pending.noResponse, m_pending.dismissResponse));
}

bool CFrontendDialog::HandleResponse(const char* ownerPackage, void* sender, std::uint32_t message)
{
    if (message <= ResponseBase || message > ResponseBase + m_responseSerial) return false;
    // Consume duplicate/stale replies without forwarding them to stock actions.
    if (!m_pending.request || !sender || !ownerPackage ||
        !GameMemory::IsReadable(ownerPackage, m_pending.description.ownerPackage.size() + 1) ||
        lstrcmpiA(ownerPackage, m_pending.description.ownerPackage.c_str())) return true;
    if (!IsOwnerCurrent()) { Invalidate(); return true; }
    DialogCallback callback;
    if (message == m_pending.yesResponse) callback = std::move(m_pending.yes);
    else if (message == m_pending.noResponse) callback = std::move(m_pending.no);
    else if (message == m_pending.dismissResponse) callback = std::move(m_pending.description.onDismiss);
    else return true;
    m_pending = {}; // Callback may open another dialog or destroy its owner.
    if (callback) callback(sender);
    return true;
}
} // namespace cpa::nfs
