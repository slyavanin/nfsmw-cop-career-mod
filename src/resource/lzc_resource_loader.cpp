#include "resource/lzc_resource_loader.hpp"
#include "platform/logger.hpp"
#include "platform/x86.hpp"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include "platform/game_memory.hpp"
#include "platform/code_patch.hpp"
#include "platform/mw05/executable_profile.hpp"
#include "platform/mw05/native.hpp"

namespace cpa
{
namespace
{
constexpr std::uint32_t kJdlzFlagSentinel = 0x100u;
constexpr std::uint32_t kJdlzLongLengthMask = 0xF0u;
constexpr std::uint32_t kJdlzShortDistanceMask = 0x0Fu;
constexpr std::uint32_t kJdlzLongDistanceMask = 0xE0u;
constexpr std::uint32_t kJdlzShortLengthMask = 0x1Fu;
constexpr std::uint32_t kFngChunkType = 0xB3300000u;
constexpr std::size_t kJdlzMagicSize = 4u;
constexpr std::size_t kJdlzVersionOffset = 4;
constexpr std::uint8_t kJdlzVersion = 2u;
constexpr std::size_t kJdlzHeaderSizeOffset = 5;
constexpr std::size_t kJdlzOutputSizeOffset = 8u;
constexpr std::size_t kJdlzInputSizeOffset = 12u;
constexpr std::size_t kJdlzFlagBytes = 2u;
constexpr std::size_t kJdlzReferenceBytes = 2u;
constexpr unsigned kJdlzLongLengthShift = 4u;
constexpr unsigned kJdlzLongDistanceShift = 3u;
constexpr std::size_t kJdlzMinimumMatchLength = 3u;
constexpr std::size_t kJdlzLongDistanceBias = 17u;
constexpr std::size_t kFngChunkHeaderSize = 8u;
constexpr std::size_t kFngChunkSizeOffset = 4u;

constexpr std::size_t kJdlzHeaderSize = 0x10u;

std::uint32_t ReadU32(const std::uint8_t* bytes)
{
    std::uint32_t value = 0;
    std::memcpy(&value, bytes, sizeof(value));
    return value;
}
} // namespace

bool CLzcResourceLoader::EnsureQueued(ResourceId resource)
{
    return resource < m_resourceCount && QueueResource(resource, 0u, 0u, true);
}

bool CLzcResourceLoader::IsReady(ResourceId resource) const
{
    return resource < m_resourceCount && m_runtime[resource].state == static_cast<long>(EState::Ready);
}

CLzcResourceLoader::ResourceId CLzcResourceLoader::Register(const SDescriptor& descriptor)
{
    if (m_installed || m_resourceCount == MaximumResources || !descriptor.id || !descriptor.path)
    {
        return InvalidResource;
    }
    const auto index = m_resourceCount++;
    m_descriptors[index] = descriptor;
    m_runtime[index].owner = this;
    m_runtime[index].index = index;
    return index;
}

void* CPA_CDECL CLzcResourceLoader::HookCreateResourceFile(
    const char* path,
    std::uint32_t phase,
    std::uint32_t memoryClass,
    std::uint32_t fileOffset,
    std::uint32_t sizeOverride
)
{
    CLzcResourceLoader* loader = s_instance;
    if (!loader)
    {
        return nullptr;
    }
    native::ResourceFile* resource = loader->CreateOriginal(path, phase, memoryClass, fileOffset, sizeOverride);
    if (resource)
    {
        loader->QueueFollowers(path, phase, memoryClass);
    }
    return resource;
}

void CPA_CDECL CLzcResourceLoader::OnResourceReady(void* context)
{
    auto* runtime = static_cast<SRuntime*>(context);
    if (!runtime || !runtime->owner || runtime->index >= runtime->owner->m_resourceCount)
    {
        return;
    }
    CLzcResourceLoader* loader = runtime->owner;
    const SDescriptor& descriptor = loader->m_descriptors[runtime->index];
    InterlockedExchange(&runtime->state, static_cast<long>(EState::Ready));
    static constexpr std::size_t kLineCapacity = 192;
    char line[kLineCapacity]{};
    wsprintfA(line, "resource '%s' completed native registration", descriptor.id);
    loader->NFSLog(line);
    if (descriptor.completed)
    {
        descriptor.completed(ResourceLoadResult::Ready);
    }
}

void CLzcResourceLoader::QueueFollowers(const char* nativePath, std::uint32_t phase, std::uint32_t memoryClass)
{
    if (!nativePath)
    {
        return;
    }
    for (std::size_t index = 0; index < m_resourceCount; ++index)
    {
        const SDescriptor& descriptor = m_descriptors[index];
        if (descriptor.nativeParent && lstrcmpiA(nativePath, descriptor.nativeParent) == 0)
        {
            QueueResource(index, phase, memoryClass, false);
        }
    }
}

bool CLzcResourceLoader::QueueResource(
    std::size_t index,
    std::uint32_t inheritedPhase,
    std::uint32_t inheritedMemoryClass,
    bool explicitRequest
)
{
    if (!m_installed || index >= m_resourceCount || !m_createOriginal || !m_startResourceFile)
    {
        return false;
    }
    SDescriptor& descriptor = m_descriptors[index];
    SRuntime& runtime = m_runtime[index];
    if (explicitRequest && !descriptor.allowExplicitQueue)
    {
        static constexpr std::size_t kLineCapacity = 192;
        char line[kLineCapacity]{};
        wsprintfA(line, "resource '%s' rejected late queue; native parent phase is required", descriptor.id);
        NFSLog(line);
        return false;
    }
    if (InterlockedCompareExchange(
            &runtime.state,
            static_cast<long>(EState::Queueing),
            static_cast<long>(EState::Idle)
        ) != static_cast<long>(EState::Idle))
    {
        return runtime.state == static_cast<long>(EState::Queued) || runtime.state == static_cast<long>(EState::Ready);
    }
    if (!PrepareResource(descriptor, runtime))
    {
        return false;
    }

    const std::uint32_t phase = descriptor.inheritParentContext && !explicitRequest
                                    ? inheritedPhase
                                    : descriptor.explicitPhase;
    const std::uint32_t memoryClass = descriptor.inheritParentContext && !explicitRequest
                                          ? inheritedMemoryClass
                                          : descriptor.explicitMemoryClass;
    native::ResourceFile* resource = CreateOriginal(descriptor.path, phase, memoryClass, 0u, 0u);
    if (!resource)
    {
        InterlockedExchange(&runtime.state, static_cast<long>(EState::Failed));
        if (descriptor.completed)
        {
            descriptor.completed(ResourceLoadResult::AllocationFailed);
        }
        static constexpr std::size_t kLineCapacity = 192;
        char line[kLineCapacity]{};
        wsprintfA(line, "resource '%s' native allocation failed", descriptor.id);
        NFSLogError(line);
        return false;
    }
    runtime.resource = resource;
    InterlockedExchange(&runtime.state, static_cast<long>(EState::Queued));
    nfs::ResourceFileView(resource).Start(m_startResourceFile, &OnResourceReady, &runtime);
    static constexpr std::size_t kLineCapacity = 256;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "resource '%s' queued after %s (phase=%lu memory=%lu)",
        descriptor.id,
        explicitRequest ? "explicit safe point" : descriptor.nativeParent,
        static_cast<unsigned long>(phase),
        static_cast<unsigned long>(memoryClass)
    );
    NFSLog(line);
    return true;
}

bool CLzcResourceLoader::PrepareResource(const SDescriptor& descriptor, SRuntime& runtime)
{
    if (!ValidateResource(descriptor))
    {
        InterlockedExchange(&runtime.state, static_cast<long>(EState::Idle));
        if (!runtime.missingLogged)
        {
            static constexpr std::size_t kLineCapacity = 256;
            char line[kLineCapacity]{};
            wsprintfA(line, "resource '%s' missing or invalid at %s", descriptor.id, descriptor.path);
            NFSLogWarning(line);
            runtime.missingLogged = true;
        }
        return false;
    }
    if (descriptor.prepare && !descriptor.prepare())
    {
        InterlockedExchange(&runtime.state, static_cast<long>(EState::Idle));
        static constexpr std::size_t kLineCapacity = 192;
        char line[kLineCapacity]{};
        wsprintfA(line, "resource '%s' prepare callback failed", descriptor.id);
        NFSLogError(line);
        return false;
    }

    return true;
}

bool CLzcResourceLoader::ValidateResource(const SDescriptor& descriptor) const
{
    return descriptor.format == EFormat::Jdlz ? ValidateArchive(descriptor.path) : ValidateTexturePack(descriptor.path);
}

bool CLzcResourceLoader::ValidateArchive(const char* path) const
{
    if (!path || !*path)
    {
        return false;
    }
    WIN32_FILE_ATTRIBUTE_DATA attributes{};
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &attributes) || (
            attributes.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 || attributes.nFileSizeHigh != 0 || attributes.
        nFileSizeLow < kJdlzHeaderSize)
    {
        return false;
    }
    HANDLE file = CreateFileA(
        path,
        GENERIC_READ,
        FILE_SHARE_READ,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );
    if (file == INVALID_HANDLE_VALUE)
    {
        return false;
    }
    std::vector<std::uint8_t> bytes(attributes.nFileSizeLow);
    DWORD bytesRead = 0;
    const bool read = ReadFile(file, bytes.data(), bytes.size(), &bytesRead, nullptr) != FALSE;
    CloseHandle(file);
    if (!read || bytesRead != bytes.size() || std::memcmp(bytes.data(), "JDLZ", kJdlzMagicSize) != 0 || bytes[
            kJdlzVersionOffset] != kJdlzVersion || bytes[kJdlzHeaderSizeOffset] != kJdlzHeaderSize || ReadU32(
            bytes.data() + kJdlzOutputSizeOffset
        ) < kFngChunkHeaderSize || ReadU32(bytes.data() + kJdlzInputSizeOffset) != bytes.size() || bytes.size() <
        kJdlzHeaderSize + kJdlzFlagBytes)
    {
        return false;
    }

    // Mirror speed.exe's 0x0064DB40 termination rule. Common JDLZ library
    // decoders stop when the declared output size is reached; the game keeps
    // consuming until the compressed byte count reaches zero and refreshes
    // an exhausted flag register after the final token. Rejecting a missing
    // tail flag here prevents the native decoder from reading arbitrary bytes
    // and interpreting them as an output-overrunning match.
    const std::size_t outputSize = ReadU32(bytes.data() + kJdlzOutputSizeOffset);
    std::size_t outputPosition = 0u;
    std::size_t readPosition = kJdlzHeaderSize + kJdlzFlagBytes;
    std::size_t remaining = bytes.size() - (kJdlzHeaderSize + kJdlzFlagBytes);
    std::uint32_t primaryFlags = static_cast<std::uint32_t>(bytes[kJdlzHeaderSize]) + kJdlzFlagSentinel;
    std::uint32_t secondaryFlags = static_cast<std::uint32_t>(bytes[kJdlzHeaderSize + 1u]) + kJdlzFlagSentinel;
    while (remaining != 0u)
    {
        if ((primaryFlags & 1u) != 0u)
        {
            if (remaining < kJdlzReferenceBytes || readPosition + kJdlzReferenceBytes > bytes.size())
            {
                return false;
            }
            const std::uint32_t first = bytes[readPosition];
            const std::uint32_t second = bytes[readPosition + 1u];
            readPosition += kJdlzReferenceBytes;
            remaining -= kJdlzReferenceBytes;
            std::size_t length = 0u;
            std::size_t distance = 0u;
            if ((secondaryFlags & 1u) != 0u)
            {
                length = second | ((first & kJdlzLongLengthMask) << kJdlzLongLengthShift);
                length += kJdlzMinimumMatchLength;
                distance = (first & kJdlzShortDistanceMask) + 1u;
            }
            else
            {
                distance = second | ((first & kJdlzLongDistanceMask) << kJdlzLongDistanceShift);
                distance += kJdlzLongDistanceBias;
                length = (first & kJdlzShortLengthMask) + kJdlzMinimumMatchLength;
            }
            if (distance > outputPosition || outputPosition > outputSize || length > outputSize - outputPosition)
            {
                return false;
            }
            outputPosition += length;
            secondaryFlags >>= 1u;
        }
        else
        {
            if (readPosition >= bytes.size())
            {
                return false;
            }
            ++readPosition;
            --remaining;
            if (outputPosition < outputSize)
            {
                ++outputPosition;
            }
        }
        primaryFlags >>= 1u;
        if (primaryFlags == 1u)
        {
            if (remaining == 0u || readPosition >= bytes.size())
            {
                return false;
            }
            primaryFlags = static_cast<std::uint32_t>(bytes[readPosition++]) + kJdlzFlagSentinel;
            --remaining;
        }
        if (secondaryFlags == 1u)
        {
            if (remaining == 0u || readPosition >= bytes.size())
            {
                return false;
            }
            secondaryFlags = static_cast<std::uint32_t>(bytes[readPosition++]) + kJdlzFlagSentinel;
            --remaining;
        }
    }
    return outputPosition == outputSize && readPosition == bytes.size();
}

bool CLzcResourceLoader::ValidateTexturePack(const char* path) const
{
    if (!path || !*path)
    {
        return false;
    }
    WIN32_FILE_ATTRIBUTE_DATA attributes{};
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &attributes) || (
            attributes.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 || attributes.nFileSizeHigh != 0 || attributes.
        nFileSizeLow < kFngChunkHeaderSize)
    {
        return false;
    }
    HANDLE file = CreateFileA(
        path,
        GENERIC_READ,
        FILE_SHARE_READ,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );
    if (file == INVALID_HANDLE_VALUE)
    {
        return false;
    }
    std::uint8_t header[kFngChunkHeaderSize]{};
    DWORD bytesRead = 0;
    const bool read = ReadFile(file, header, sizeof(header), &bytesRead, nullptr) != FALSE;
    CloseHandle(file);
    if (!read || bytesRead != sizeof(header))
    {
        return false;
    }
    return ReadU32(header) == kFngChunkType && ReadU32(header + kFngChunkSizeOffset) + kFngChunkHeaderSize == attributes
           .nFileSizeLow;
}

native::ResourceFile* CLzcResourceLoader::CreateOriginal(
    const char* path,
    std::uint32_t phase,
    std::uint32_t memoryClass,
    std::uint32_t fileOffset,
    std::uint32_t sizeOverride
) const
{
    return nfs::ResourceFileView::Create(
        m_createOriginal,
        path,
        phase,
        memoryClass,
        fileOffset,
        sizeOverride
    ).GetNativeObject();
}

void CLzcResourceLoader::NFSLog(const char* message) const
{
    if (m_log && message)
    {
        m_log(message);
    }
}

CLzcResourceLoader* CLzcResourceLoader::s_instance = nullptr;
} // namespace cpa
