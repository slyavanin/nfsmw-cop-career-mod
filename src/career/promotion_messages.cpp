#include "career/promotion_messages.hpp"

#include "career/police_career_menu.hpp"
#include "campaign/police_fleet.hpp"
#include "nfs/frontend_database.hpp"
#include "nfs/mw05/constants.hpp"

#include <cstdio>
#include <cstring>
#include <cwchar>
#include <iterator>

namespace cpa::career
{
bool CareerPromotionMessages::Bind(CPoliceCareerProfile& profile, CPoliceCareerMenu& menu,
                                   nfs::Phone& phone, nfs::CGameLanguage& language)
{
    Unbind();
    m_profile = &profile;
    m_menu = &menu;
    m_phone = &phone;
    m_language = &language;
    const bool messageRegistered = phone.AddMessageSource([](void* owner, unsigned id, nfs::PhoneMessage*& message)
    {
        return static_cast<CareerPromotionMessages*>(owner)->ResolveMessage(id, message);
    }, this);
    const bool textRegistered = language.AddTextSource([](void* owner, std::uint32_t key, const char*& text)
    {
        return static_cast<CareerPromotionMessages*>(owner)->ResolveText(key, text);
    }, this);
    if (!messageRegistered || !textRegistered) { Unbind(); return false; }
    return true;
}

CareerPromotionMessages::~CareerPromotionMessages() { Unbind(); }

void CareerPromotionMessages::Unbind()
{
    if (m_phone) { m_phone->RemoveMessageSource(this); }
    if (m_language) { m_language->RemoveTextSource(this); }
    m_phone = nullptr;
    m_language = nullptr;
    m_menu = nullptr;
    m_profile = nullptr;
}

const char* CareerPromotionMessages::Text(const char* english, const wchar_t* russian,
                                         char* buffer, int capacity) const
{
    lstrcpynA(buffer, english, capacity);
    if (m_language->IsLanguage(game::frontend_language::Russian))
    {
        m_language->EncodeText(russian, buffer, capacity);
    }
    return buffer;
}

bool CareerPromotionMessages::ResolveMessage(unsigned id, nfs::PhoneMessage*& message)
{
    if (id < kFirstPromotionMessageId || id >= kPromotionMessageEnd) { return false; }
    message = m_profile && m_menu && m_menu->HasActivePoliceCareer() ? m_profile->PromotionMessage(id - kFirstPromotionMessageId) : &m_absent;
    return true;
}

bool CareerPromotionMessages::ResolveText(std::uint32_t key, const char*& text)
{
    // Private SMS IDs never overlap native IDs [0,149]. The text is stable
    // for a historical promotion and does not depend on today's selected car.
    if (m_profile && m_profile->HasActivePoliceProfile())
    {
        static const auto keys = []
        {
            std::array<std::array<std::uint32_t, kPhoneTextPartCount>, kPromotionMessageCount> result{};
            for (unsigned i = 0; i < kPromotionMessageCount; ++i)
            {
                for (unsigned part = 0; part < kPhoneTextPartCount; ++part)
                {
                    static constexpr std::size_t kNameCapacity = 64;
                    char name[kNameCapacity]{};
                    std::snprintf(
                        name,
                        sizeof(name),
                        "SMS_MESSAGE_%u%s",
                        kFirstPromotionMessageId + i,
                        part == kPhoneSenderPart ? "_FROM" : part == kPhoneSubjectPart ? "_SUBJECT" : ""
                    );
                    result[i][part] = nfs::CGameLanguage::HashKey(name);
                }
            }
            return result;
        }();
        for (unsigned i = 0; i < kPromotionMessageCount; ++i)
        {
            for (unsigned part = 0; part < kPhoneTextPartCount; ++part)
            {
                if (keys[i][part] != key)
                {
                    continue;
                }
                if (part == kPhoneSenderPart)
                {
                    text = Text("Police Department", L"Управление полиции", m_text[i][part], kPhoneTextCapacity);
                    return true;
                }
                if (part == kPhoneSubjectPart)
                {
                    text = Text("Service promotion", L"Повышение по службе", m_text[i][part], kPhoneTextCapacity);
                    return true;
                }
                const auto bin = static_cast<std::uint8_t>(kPromotionFirstBin - i);
                const auto* definition = PoliceCareerProgression::RankForBin(bin);
                if (!definition)
                {
                    text = nullptr;
                    return true;
                }
                const char* rank = definition->displayName;
                const wchar_t* rankRu = definition->russianDisplayName;
                static constexpr std::size_t kVehiclesCapacity = 512;
                char vehicles[kVehiclesCapacity]{};
                static constexpr std::size_t kVehiclesRuCapacity = 512;
                wchar_t vehiclesRu[kVehiclesRuCapacity]{};
                const auto unlocked = PoliceFleetProgression::NewlyUnlockedVehicleMask(
                    static_cast<std::uint8_t>(bin + 1u),
                    bin
                );
                for (std::size_t j = 0; j < PoliceFleetProgression::Vehicles().size(); ++j)
                {
                    if (!(unlocked & (1u << j)))
                    {
                        continue;
                    }
                    const auto& vehicle = PoliceFleetProgression::Vehicles()[j];
                    const auto used = std::strlen(vehicles);
                    const auto usedRu = std::wcslen(vehiclesRu);
                    std::snprintf(
                        vehicles + used,
                        sizeof(vehicles) - used,
                        "%s%s",
                        used ? ", " : "",
                        vehicle.displayName
                    );
                    std::swprintf(
                        vehiclesRu + usedRu,
                        std::size(vehiclesRu) - usedRu,
                        L"%ls%ls",
                        usedRu ? L", " : L"",
                        vehicle.russianDisplayName
                    );
                }
                const char* vehicle = unlocked ? vehicles : "No new vehicles at this stage.";
                const wchar_t* vehicleRu = unlocked ? vehiclesRu : L"На этом этапе новые автомобили не открыты.";
                char english[kPhoneTextCapacity]{};
                wchar_t russian[kPhoneTextCapacity]{};
                std::snprintf(
                    english,
                    sizeof(english),
                    "Service promotion: %s.\nVehicles unlocked: %s\nEligible service vehicles are available at the "
                    "dealer for $0.",
                    rank,
                    vehicle
                );
                std::swprintf(
                    russian,
                    kPhoneTextCapacity,
                    L"Повышение по службе: %ls.\nОткрытые автомобили: %ls\nДоступные служебные машины можно "
                    L"получить у дилера за 0.",
                    rankRu,
                    vehicleRu
                );
                text = Text(english, russian, m_text[i][part], kPhoneTextCapacity);
                return true;
            }
        }
    }
    return false;
}
void CareerPromotionMessages::Update()
{
    if (!m_profile || !m_menu || !m_menu->HasActivePoliceCareer())
    {
        return;
    }
    const DWORD now = GetTickCount();
    if (now - m_lastAttempt < kPhoneDeliveryRetryMs)
    {
        return;
    }
    m_lastAttempt = now;
    const auto& phone = *m_phone;
    if (!nfs::FrontendDatabaseView::Get().GetUserProfile().GetNativeObject() || !phone.CanQueueMessage())
    {
        return;
    }
    const auto before = m_profile->State().promotionMessages;
    for (unsigned i = 0; i < kPromotionMessageCount; ++i)
    {
        if (before[i].flags != kPhoneMessagePending)
        {
            continue;
        }
        auto* message = m_profile->PromotionMessage(i);
        if (!message || message->flags != kPhoneMessagePending)
        {
            continue;
        }
        message->flags = 0u;
        phone.QueueMessage(kFirstPromotionMessageId + i);
        // Keep pending mail durable until the native queue actually delivers
        // it. If a world transition drops the queue, the next HUD requeues it.
        if (message->flags == 0u)
        {
            message->flags = kPhoneMessagePending;
        }
        m_profile->FlushActive();
    }
    // Native phone controls change flags through SMSDatum pointers. Persist
    // those changes after returning to the HUD, even without a native save.
    const auto identity = m_profile->ActiveIdentity();
    const auto messages = m_profile->State().promotionMessages;
    if (identity != m_lastIdentity || std::memcmp(messages.data(), m_lastMessages.data(), sizeof(messages)))
    {
        if (m_profile->FlushActive())
        {
            m_lastIdentity = identity;
            m_lastMessages = messages;
        }
    }
}
} // namespace cpa::career
