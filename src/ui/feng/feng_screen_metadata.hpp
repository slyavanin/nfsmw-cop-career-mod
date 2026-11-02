#pragma once
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Types/FEngScreenFactory.h>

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
    native::FEngScreenFactoryRecord* GetFactory() const;
    void SetFactory(native::FEngScreenFactoryRecord* factory) const;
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
