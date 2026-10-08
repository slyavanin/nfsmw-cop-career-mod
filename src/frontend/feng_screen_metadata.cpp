#include "frontend/feng_screen_metadata.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
namespace
{
constexpr std::size_t kMetadataFactoryRecordOffset = 0x28u;
constexpr std::size_t kMetadataScreenOffset = 0x1Cu;

constexpr std::uint32_t kUncompressedResourceChunk = 0x00030203u;
constexpr std::uint32_t kFEngChunkSignature = 0xE76E4546u;
constexpr std::uint32_t kPackageHeaderSignature = 0x64486B50u;
constexpr std::size_t kResourcePayloadOffset = 0x08u;
constexpr std::size_t kFEngSignatureOffset = 0x00u;
constexpr std::size_t kPackageSignatureOffset = 0x08u;
constexpr std::size_t kPackageVersionOffset = 0x10u;
constexpr std::size_t kPackageNameOffset = 0x28u;
constexpr std::uint32_t kMinimumPackageVersion = 0x00020000u;
} // namespace
static_assert(sizeof(FEngScreenConstructorData) == 12);
static_assert(sizeof(FEngScreenFactoryRecord) == 8);

bool FEngScreenMetadataView::IsValid() const
{
    return GameMemory::IsReadable(m_object, kMetadataFactoryRecordOffset + sizeof(void*));
}

FEngScreenFactoryRecord* FEngScreenMetadataView::GetFactory() const
{
    return IsValid() ? game::GetField<FEngScreenFactoryRecord*>(m_object, kMetadataFactoryRecordOffset) : nullptr;
}

void FEngScreenMetadataView::SetFactory(FEngScreenFactoryRecord* factory) const
{
    if (IsValid())
    {
        game::GetField<FEngScreenFactoryRecord*>(m_object, kMetadataFactoryRecordOffset) = factory;
    }
}

native::FrontendScreen* FEngScreenMetadataView::GetScreen() const
{
    return IsValid() ? game::GetField<native::FrontendScreen*>(m_object, kMetadataScreenOffset) : nullptr;
}

void FEngScreenMetadataView::SetScreen(native::FrontendScreen* screen) const
{
    if (IsValid())
    {
        game::GetField<native::FrontendScreen*>(m_object, kMetadataScreenOffset) = screen;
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
