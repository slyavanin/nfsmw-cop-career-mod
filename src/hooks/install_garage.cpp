#include "hooks/garage_hooks.hpp"
#include "nfs/mw05/addresses.hpp"
#include "nfs/mw05/executable_profile.hpp"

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
    constexpr std::uint8_t list[] = {0x83, 0xEC, 0x0C, 0x53, 0x8B, 0xD9};
    constexpr std::uint8_t price[] = {0x8B, 0x41, 0x04, 0x83, 0xEC, 0x14};
    constexpr std::uint8_t sms[] = {0x8B, 0x44, 0x24, 0x04, 0x3D, 0x96, 0x00, 0x00, 0x00};
    constexpr std::uint8_t language[] = {0x53, 0x8B, 0x1D, 0x80, 0xCF, 0x91, 0x00};
    constexpr std::uint8_t mailbox[] = {0xBF, 0x95, 0x00, 0x00, 0x00};
    std::uint8_t extendedMailbox[] = {0xBF, 0, 0, 0, 0};
    std::memcpy(extendedMailbox + 1, &mailboxLastId, sizeof(mailboxLastId));
    if (!listHook.Attach(game::address::function::BuildDealerCarList, listCallback, list, sizeof(list)) || !priceHook.
        Attach(game::address::function::GetDealerCarPrice, priceCallback, price, sizeof(price)) || !smsHook.Attach(
            game::address::function::GetSmsMessage,
            smsCallback,
            sms,
            sizeof(sms)
        ) || !languageHook.Attach(
            game::address::function::GetLocalizedString,
            languageCallback,
            language,
            sizeof(language)
        ) || !CodePatcher::Patch(
            game::address::function::MailboxMessageLimitPatch,
            mailbox,
            extendedMailbox,
            sizeof(mailbox),
            false
        ))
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
