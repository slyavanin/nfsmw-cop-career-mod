#pragma once

#include "career/police_career_profile.hpp"
#include "ui/language/language.hpp"

namespace cpa::runtime
{
class CCareerSystem;
}

namespace cpa::career
{

// Phone application: promotion content and career-profile storage adapter.
class CareerPromotionMessages final
{
public:
    CareerPromotionMessages() = default;
    CareerPromotionMessages(const CareerPromotionMessages&) = delete;
    CareerPromotionMessages& operator=(const CareerPromotionMessages&) = delete;
    ~CareerPromotionMessages();
    void Unbind();
    bool Bind(
        CPoliceCareerProfile& profile, runtime::CCareerSystem& career, nfs::Phone& phone, nfs::CGameLanguage& language);

private:
    bool ResolveMessage(unsigned id, nfs::PhoneMessage*& message);
    bool ResolveText(std::uint32_t key, const char*& text);
    const char* GetText(const char* english, const wchar_t* russian, char* buffer, int capacity) const;

    CPoliceCareerProfile* m_profile = nullptr;
    runtime::CCareerSystem* m_career = nullptr;
    nfs::Phone* m_phone = nullptr;
    nfs::CGameLanguage* m_language = nullptr;
    char m_text[kPromotionMessageCount][kPhoneTextPartCount][kPhoneTextCapacity]{};
};
} // namespace cpa::career
