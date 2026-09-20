#pragma once
#include "platform/mw05/types.hpp"
#include "frontend/fe_object.hpp"
namespace cpa::nfs
{
// Native package identity, borrowed only for a live frontend callback.
class FEPackageView final
{
public:
    explicit FEPackageView(
    native::FEPackage* package = nullptr) :
        m_package(package)
    {
    }
    native::FEPackage* GetNativeObject() const
    {
        return m_package;
    }
    bool IsValid() const;
    const char* GetName() const;
    FEObjectView FindObject(std::uint32_t hash) const;
    // Source must belong to this package. Clone is immediately linked into this package, which owns its lifetime.
    bool CloneAfter(FEObjectView source, std::uint32_t name) const;

private:
    native::FEPackage* m_package;
};
} // namespace cpa::nfs
