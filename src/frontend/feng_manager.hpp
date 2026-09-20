#pragma once
#include "frontend/fe_package.hpp"
namespace cpa::nfs
{
class FEngManagerView final
{
public:
    static FEngManagerView Get();
    void* GetNativeObject() const
    {
        return m_manager;
    }
    FEPackageView FindPackage(const char* name) const;

private:
    explicit FEngManagerView(
    void* manager) :
        m_manager(manager)
    {
    }
    void* m_manager;
};
} // namespace cpa::nfs
