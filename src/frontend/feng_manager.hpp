#pragma once
#include "platform/mw05/types.hpp"
#include "frontend/fe_package.hpp"
namespace cpa::nfs
{
class FEngManagerView final
{
public:
    static FEngManagerView Get();
    native::FEngManager* GetNativeObject() const
    {
        return m_manager;
    }
    FEPackageView FindPackage(const char* name) const;

private:
    explicit FEngManagerView(
    native::FEngManager* manager) :
        m_manager(manager)
    {
    }
    native::FEngManager* m_manager;
};
} // namespace cpa::nfs
