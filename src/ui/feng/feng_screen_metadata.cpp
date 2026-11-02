#include "ui/feng/feng_screen_metadata.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Abi/FEngResource.h>
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
namespace
{
using namespace mw05::abi::feng_resource;
} // namespace
static_assert(sizeof(native::FEngScreenConstructorData) == 12);
static_assert(sizeof(native::FEngScreenFactoryRecord) == 8);

bool FEngScreenMetadataView::IsValid() const
{
    return GameMemory::IsReadable(m_object, kMetadataFactoryRecordOffset + sizeof(void*));
}

native::FEngScreenFactoryRecord* FEngScreenMetadataView::GetFactory() const
{
    return IsValid() ? mw05::GetField<native::FEngScreenFactoryRecord*>(m_object, kMetadataFactoryRecordOffset) : nullptr;
}

void FEngScreenMetadataView::SetFactory(native::FEngScreenFactoryRecord* factory) const
{
    if (IsValid())
    {
        mw05::GetField<native::FEngScreenFactoryRecord*>(m_object, kMetadataFactoryRecordOffset) = factory;
    }
}

native::FrontendScreen* FEngScreenMetadataView::GetScreen() const
{
    return IsValid() ? mw05::GetField<native::FrontendScreen*>(m_object, kMetadataScreenOffset) : nullptr;
}

void FEngScreenMetadataView::SetScreen(native::FrontendScreen* screen) const
{
    if (IsValid())
    {
        mw05::GetField<native::FrontendScreen*>(m_object, kMetadataScreenOffset) = screen;
    }
}

const char* FEngResourceChunkView::GetPackageName() const
{
    const auto* const pChunk = reinterpret_cast<const std::uint8_t*>(m_object);
    if (!GameMemory::IsReadable(pChunk, kResourcePayloadOffset + kPackageNameOffset + 1u) || *reinterpret_cast<const
            std::uint32_t*>(pChunk) != kUncompressedResourceChunk)
    {
        return nullptr;
    }
    const auto* const pPayload = pChunk + kResourcePayloadOffset;
    if (*reinterpret_cast<const std::uint32_t*>(pPayload + kFEngSignatureOffset) != kFEngChunkSignature || *
        reinterpret_cast<const std::uint32_t*>(pPayload + kPackageSignatureOffset) != kPackageHeaderSignature || *
        reinterpret_cast<const std::uint32_t*>(pPayload + kPackageVersionOffset) < kMinimumPackageVersion)
    {
        return nullptr;
    }
    return reinterpret_cast<const char*>(pPayload + kPackageNameOffset);
}
} // namespace cpa::nfs
