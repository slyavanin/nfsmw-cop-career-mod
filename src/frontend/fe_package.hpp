#pragma once
#include "frontend/fe_object.hpp"
namespace cpa::nfs
{
// Native package identity, borrowed only for a live frontend callback.
class FEPackageView final
{
public:
    explicit FEPackageView(
    void* package = nullptr) :
        m_package(package)
    {
    }
    void* GetNativeObject() const
    {
        return m_package;
    }
    bool IsValid() const;
    const char* GetName() const;
    FEObjectView FindObject(std::uint32_t hash) const;
    // Source must belong to this package. Clone is immediately linked into this package, which owns its lifetime.
    bool CloneAfter(FEObjectView source, std::uint32_t name) const;

private:
    void* m_package;
};
} // namespace cpa::nfs
