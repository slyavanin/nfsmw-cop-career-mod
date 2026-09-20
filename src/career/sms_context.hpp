#pragma once
#include "platform/mw05/types.hpp"
namespace cpa::nfs
{
class SmsContextView final
{
public:
    static SmsContextView Get();
    bool CanQueue() const;
    bool Queue(unsigned id) const;

private:
    explicit SmsContextView(
    native::SmsContext* object) :
        m_object(object)
    {
    }
    native::SmsContext* m_object;
};
} // namespace cpa::nfs
