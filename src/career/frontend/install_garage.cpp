#include "platform/mw05/garage_hooks.hpp"
#include "career/frontend/garage_hooks.hpp"
#include "platform/mw05/addresses.hpp"
#include "platform/mw05/executable_profile.hpp"

namespace cpa::hooks
{
bool GarageHooks::Install(
    void (*logger)(const char*),
    const void* listCallback,
    const void* priceCallback,
    const void* smsCallback,
    const void* languageCallback,
    std::uint32_t mailboxLastId
)
{
    if (m_installed)
    {
        return true;
    }
    if (!listCallback || !priceCallback || !smsCallback || !languageCallback || mailboxLastId >= 255u)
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
    if (!supports(game::address::function::EncodeFrontendText, profile::kExpectedGarageEncodeFrontendText) || !supports(
            game::address::function::AllocateCarSelectNode,
            profile::kExpectedGarageAllocateCarSelectNode
        ) || !supports(game::address::function::FreeCarSelectNode, profile::kExpectedGarageFreeCarSelectNode) || !
        supports(game::address::function::QueueSmsMessage, profile::kExpectedGarageQueueSmsMessage) || !supports(
            game::address::function::SelectCarSelectIndex,
            profile::kExpectedGarageSelectCarSelectIndex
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
    if (
    !listHook.Attach(
    game::address::function::BuildDealerCarList,
    listCallback,
    game::mw05::GarageHooks::BuildDealerCarListSignature,
    sizeof(game::mw05::GarageHooks::BuildDealerCarListSignature)) ||
    !priceHook.Attach(
    game::address::function::GetDealerCarPrice,
    priceCallback,
    game::mw05::GarageHooks::GetDealerCarPriceSignature,
    sizeof(game::mw05::GarageHooks::GetDealerCarPriceSignature)) ||
    !smsHook.Attach(
    game::address::function::GetSmsMessage,
    smsCallback,
    game::mw05::GarageHooks::GetSmsMessageSignature,
    sizeof(game::mw05::GarageHooks::GetSmsMessageSignature)) ||
    !languageHook.Attach(
    game::address::function::GetLocalizedString,
    languageCallback,
    game::mw05::GarageHooks::GetLocalizedStringSignature,
    sizeof(game::mw05::GarageHooks::GetLocalizedStringSignature)) ||
    !CodePatcher::Patch(
    game::address::function::MailboxMessageLimitPatch,
    game::mw05::GarageHooks::MailboxMessageLimitSignature,
    extendedMailbox,
    sizeof(game::mw05::GarageHooks::MailboxMessageLimitSignature),
    false))
    {
        listHook.Restore();
        priceHook.Restore();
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
