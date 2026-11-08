#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Career/GarageHooksAbi.h>
#include "career/frontend/garage_hooks.hpp"
#include <NFSMODSDK/Game.MW05/Addresses.h>
#include <NFSMODSDK/Game.MW05/ExecutableProfile.h>

namespace cpa::hooks
{
bool GarageHooks::Install(
    void (*logger)(const char*),
    const void* listCallback,
    const void* smsCallback,
    const void* languageCallback,
    std::uint32_t mailboxLastId
)
{
    if (m_installed)
    {
        return true;
    }
    if (!listCallback || !smsCallback || !languageCallback || mailboxLastId >= 255u)
    {
        return false;
    }
    const auto supports = [](std::uintptr_t address, const auto& signature)
    {
        auto* code = reinterpret_cast<const std::uint8_t*>(GameMemory::Rebase(address));
        return GameMemory::IsExecutableAddress(code) && GameMemory::IsReadable(code, sizeof(signature)) && std::memcmp(
                   code,
                   signature,
                   sizeof(signature)
               ) == 0;
    };
    if (!supports(mw05::address::function::EncodeFrontendText, mw05::profile::kExpectedGarageEncodeFrontendText) || !supports(
            mw05::address::function::AllocateCarSelectNode,
            mw05::profile::kExpectedGarageAllocateCarSelectNode
        ) || !supports(mw05::address::function::FreeCarSelectNode, mw05::profile::kExpectedGarageFreeCarSelectNode) || !
        supports(mw05::address::function::QueueSmsMessage, mw05::profile::kExpectedGarageQueueSmsMessage) || !supports(
            mw05::address::function::SelectCarSelectIndex,
            mw05::profile::kExpectedGarageSelectCarSelectIndex
        ))
    {
        if (logger)
        {
            logger("Police garage adapters unavailable: native dependency signature mismatch");
        }
        return false;
    }

    std::uint8_t extendedMailbox[] = {0xBF, 0, 0, 0, 0};
    std::memcpy(extendedMailbox + 1, &mailboxLastId, sizeof(mailboxLastId));
    if (!listHook.
        Attach(
            mw05::address::function::BuildDealerCarList,
            listCallback,
            mw05::abi::GarageHooks::BuildDealerCarListSignature,
            sizeof(mw05::abi::GarageHooks::BuildDealerCarListSignature)
        ) || !smsHook.
        Attach(
            mw05::address::function::GetSmsMessage,
            smsCallback,
            mw05::abi::GarageHooks::GetSmsMessageSignature,
            sizeof(mw05::abi::GarageHooks::GetSmsMessageSignature)
        ) || !languageHook.Attach(
            mw05::address::function::GetLocalizedString,
            languageCallback,
            mw05::abi::GarageHooks::GetLocalizedStringSignature,
            sizeof(mw05::abi::GarageHooks::GetLocalizedStringSignature)
        ) || !CodePatcher::Patch(
            mw05::address::function::MailboxMessageLimitPatch,
            mw05::abi::GarageHooks::MailboxMessageLimitSignature,
            extendedMailbox,
            sizeof(mw05::abi::GarageHooks::MailboxMessageLimitSignature),
            false
        ))
    {
        listHook.Restore();
        smsHook.Restore();
        languageHook.Restore();
        if (logger)
        {
            logger("Police garage/dealer hooks rejected: executable signature mismatch or patch failure");
        }
        return false;
    }
    m_installed = true;
    return true;
}
}
