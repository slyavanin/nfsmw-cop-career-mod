#pragma once
#include "platform/mw05/types.hpp"
#include "platform/mw05/feng_screen_factory.hpp"

namespace cpa::nfs
{
class FEngScreenMetadataView final
{
public:
    explicit FEngScreenMetadataView(native::FEngScreenMetadata* object) :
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
    explicit FEngResourceChunkView(const native::FEngResourceChunk* object) :
        m_object(object)
    {
    }

    const char* GetPackageName() const;

private:
    const native::FEngResourceChunk* m_object;
};
} // namespace cpa::nfs
