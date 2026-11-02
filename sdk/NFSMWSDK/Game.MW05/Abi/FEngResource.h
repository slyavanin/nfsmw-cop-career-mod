#pragma once

#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05::abi::feng_resource
{
inline constexpr std::size_t kMetadataFactoryRecordOffset = 0x28u;
inline constexpr std::size_t kMetadataScreenOffset = 0x1Cu;

inline constexpr std::uint32_t kUncompressedResourceChunk = 0x00030203u;
inline constexpr std::uint32_t kFEngChunkSignature = 0xE76E4546u;
inline constexpr std::uint32_t kPackageHeaderSignature = 0x64486B50u;
inline constexpr std::size_t kResourcePayloadOffset = 0x08u;
inline constexpr std::size_t kFEngSignatureOffset = 0x00u;
inline constexpr std::size_t kPackageSignatureOffset = 0x08u;
inline constexpr std::size_t kPackageVersionOffset = 0x10u;
inline constexpr std::size_t kPackageNameOffset = 0x28u;
inline constexpr std::uint32_t kMinimumPackageVersion = 0x00020000u;
} // namespace NFSMWSDK::MW05::abi::feng_resource
