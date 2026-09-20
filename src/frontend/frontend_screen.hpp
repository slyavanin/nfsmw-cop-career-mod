#pragma once
#include "platform/mw05/types.hpp"
namespace cpa::nfs
{
class FrontendScreenView final
{
public:
    explicit FrontendScreenView(
    native::FrontendScreen* object) :
        m_object(object)
    {
    }
    const char* GetPackageName() const;

private:
    native::FrontendScreen* m_object;
};
} // namespace cpa::nfs
