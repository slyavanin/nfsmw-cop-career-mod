#pragma once
#include "platform/mw05/types.hpp"
#include "platform/calling_conventions.hpp"
namespace cpa::nfs
{
// Only the established three pointer fields; pointee ownership remains native.
struct FEngScreenConstructorData final
{
    const char* packageName;
    native::FrontendOwner* frontendOwner;
    native::FrontendScreenContext* context;
};
using FEngScreenFactory = native::FrontendScreen*(CPA_CDECL*)(FEngScreenConstructorData*);
struct FEngScreenFactoryRecord final
{
    const char* szPackageName = nullptr;
    FEngScreenFactory pFactory = nullptr;
};
class FEngScreenMetadataView final
{
public:
    explicit FEngScreenMetadataView(
    native::FEngScreenMetadata* object) :
        m_object(object)
    {
    }
    bool IsValid() const;
    FEngScreenFactoryRecord* GetFactory() const;
    void SetFactory(FEngScreenFactoryRecord* factory) const;
    native::FrontendScreen* GetScreen() const;
    void SetScreen(native::FrontendScreen* screen) const;

private:
    native::FEngScreenMetadata* m_object;
};
class FEngResourceChunkView final
{
public:
    explicit FEngResourceChunkView(
    const native::FEngResourceChunk* object) :
        m_object(object)
    {
    }
    const char* GetPackageName() const;

private:
    const native::FEngResourceChunk* m_object;
};
} // namespace cpa::nfs
