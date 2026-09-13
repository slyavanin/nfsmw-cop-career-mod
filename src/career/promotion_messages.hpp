#pragma once

#include "career/police_career_profile.hpp"
#include "nfs/language.hpp"

namespace cpa::career
{
class CPoliceCareerMenu;

// Application-specific promotion content/delivery. Phone and language APIs
// remain generic; message records stay in the profile at native-visible addresses.
class CareerPromotionMessages final
{
public:
    CareerPromotionMessages() = default;
    CareerPromotionMessages(const CareerPromotionMessages&) = delete;
    CareerPromotionMessages& operator=(const CareerPromotionMessages&) = delete;
    ~CareerPromotionMessages();
    void Unbind();
    bool Bind(CPoliceCareerProfile& profile, CPoliceCareerMenu& menu, nfs::Phone& phone, nfs::CGameLanguage& language);
    void Update();

private:
    bool ResolveMessage(unsigned id, nfs::PhoneMessage*& message);
    bool ResolveText(std::uint32_t key, const char*& text);
    const char* Text(const char* english, const wchar_t* russian, char* buffer, int capacity) const;

    CPoliceCareerProfile* m_profile = nullptr;
    CPoliceCareerMenu* m_menu = nullptr;
    nfs::Phone* m_phone = nullptr;
    nfs::CGameLanguage* m_language = nullptr;
    nfs::PhoneMessage m_absent{kInvalidPhoneMessageId, 0u, 0u};
    char m_text[kPromotionMessageCount][kPhoneTextPartCount][kPhoneTextCapacity]{};
    DWORD m_lastAttempt = 0;
    std::uint32_t m_lastIdentity = 0;
    std::array<nfs::PhoneMessage, kPromotionMessageCount> m_lastMessages{};
};
} // namespace cpa::career
