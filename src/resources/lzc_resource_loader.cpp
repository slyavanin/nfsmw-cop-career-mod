#include "resources/lzc_resource_loader.hpp"
#include "core/x86.hpp"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include "core/game_memory.hpp"
#include "nfs/mw05/executable_profile.hpp"
#include "nfs/mw05/native.hpp"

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

constexpr char kInGameArchive[] = "GLOBAL\\INGAMEB.LZC";
constexpr char kFrontEndArchive[] = "FRONTEND\\FRONTB.LZC";
constexpr char kPoliceHudArchive[] = "SCRIPTS\\CopPlayerAlly\\Assets\\CopPlayerHUD.lzc";
constexpr char kPoliceCareerIconPack[] = "SCRIPTS\\CopPlayerAlly\\Assets\\PoliceCareerIcon.bin";
constexpr char kPoliceFrontendArchive[] = "SCRIPTS\\CopPlayerAlly\\Assets\\CopPlayerFrontend.lzc";

constexpr std::uint32_t kGlobalPhase = 1u;
constexpr std::uint32_t kGlobalMemoryClass = 0u;
constexpr std::uint32_t kInGamePhase = 3u;
constexpr std::uint32_t kCompressedMemoryClass = 9u;
constexpr std::size_t kJdlzHeaderSize = 0x10u;

std::uint32_t ReadU32(const std::uint8_t* bytes)
{
    std::uint32_t value = 0;
    std::memcpy(&value, bytes, sizeof(value));
    return value;
}
} // namespace

bool CLzcResourceLoader::Install(
    LogFn log,
    ResourceReadyFn policeCareerIconReady,
    ResourcePrepareFn policeFrontendPrepare,
    ResourceReadyFn policeFrontendReady
)
{
    if (m_installed)
    {
        return s_instance == this;
    }
    m_log = log;
    ConfigureResources(policeCareerIconReady, policeFrontendPrepare, policeFrontendReady);

    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::function::CreateResourceFile));
    constexpr std::size_t stolenSize = sizeof(profile::kExpectedCreateResourceFilePrologue);
    if (!GameMemory::IsReadable(target, stolenSize) || std::memcmp(
            target,
            profile::kExpectedCreateResourceFilePrologue,
            stolenSize
        ) != 0)
    {
        Log("ResourceFile factory signature mismatch; custom resources disabled");
        return false;
    }

    auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr,
        stolenSize + x86::RelativeBranchSize,
        MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE
    ));
    if (!trampoline)
    {
        Log("could not allocate ResourceFile factory trampoline");
        return false;
    }
    std::memcpy(trampoline, target, stolenSize);
    trampoline[stolenSize] = x86::JumpRelative;
    const auto jumpBack = reinterpret_cast<std::intptr_t>(target + stolenSize) - reinterpret_cast<std::intptr_t>(
                              trampoline + stolenSize + x86::RelativeBranchSize);
    std::memcpy(trampoline + stolenSize + 1u, &jumpBack, sizeof(jumpBack));

    const auto start = reinterpret_cast<StartResourceFileFn>(GameMemory::Rebase(
        game::address::function::StartResourceFile
    ));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(start)) || !GameMemory::IsReadable(
            reinterpret_cast<const void*>(start),
            sizeof(profile::kExpectedStartResourceFilePrologue)
        ) || std::memcmp(
            reinterpret_cast<const void*>(start),
            profile::kExpectedStartResourceFilePrologue,
            sizeof(profile::kExpectedStartResourceFilePrologue)
        ) != 0)
    {
        VirtualFree(trampoline, 0, MEM_RELEASE);
        Log("ResourceFile start method unavailable");
        return false;
    }

    DWORD oldProtect = 0;
    if (!VirtualProtect(target, stolenSize, PAGE_EXECUTE_READWRITE, &oldProtect))
    {
        VirtualFree(trampoline, 0, MEM_RELEASE);
        Log("could not make ResourceFile factory writable");
        return false;
    }

    m_trampoline = trampoline;
    m_createOriginal = reinterpret_cast<CreateResourceFileFn>(trampoline);
    m_startResourceFile = start;
    s_instance = this;
    target[0] = x86::JumpRelative;
    const auto jumpToHook = reinterpret_cast<std::intptr_t>(&HookCreateResourceFile) - reinterpret_cast<std::intptr_t>(
                                target + x86::RelativeBranchSize);
    std::memcpy(target + 1u, &jumpToHook, sizeof(jumpToHook));
    for (std::size_t index = x86::RelativeBranchSize; index < stolenSize; ++index)
    {
        target[index] = x86::Nop;
    }
    DWORD ignored = 0;
    VirtualProtect(target, stolenSize, oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), target, stolenSize);
    m_installed = true;
    Log("declarative ResourceFile registry installed before native archive phases");
    return true;
}

bool CLzcResourceLoader::EnsurePoliceHudQueued()
{
    return QueueResource(static_cast<std::size_t>(EResource::PoliceHud), 0u, 0u, true);
}

bool CLzcResourceLoader::EnsurePoliceCareerIconQueued()
{
    return QueueResource(static_cast<std::size_t>(EResource::PoliceCareerIcon), 0u, 0u, true);
}

bool CLzcResourceLoader::IsPoliceHudReady() const
{
    return IsReady(EResource::PoliceHud);
}

bool CLzcResourceLoader::IsPoliceCareerIconReady() const
{
    return IsReady(EResource::PoliceCareerIcon);
}

bool CLzcResourceLoader::IsPoliceFrontendReady() const
{
    return IsReady(EResource::PoliceFrontend);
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
    void* resource = loader->CreateOriginal(path, phase, memoryClass, fileOffset, sizeOverride);
    if (resource)
    {
        loader->QueueFollowers(path, phase, memoryClass);
    }
    return resource;
}

void CPA_CDECL CLzcResourceLoader::OnResourceReady(void* context)
{
    auto* runtime = static_cast<SRuntime*>(context);
    if (!runtime || !runtime->owner || runtime->index >= kResourceCount)
    {
        return;
    }
    CLzcResourceLoader* loader = runtime->owner;
    const SDescriptor& descriptor = loader->m_descriptors[runtime->index];
    InterlockedExchange(&runtime->state, static_cast<long>(EState::Ready));
    static constexpr std::size_t kLineCapacity = 192;
    char line[kLineCapacity]{};
    wsprintfA(line, "resource '%s' completed native registration", descriptor.id);
    loader->Log(line);
    if (descriptor.ready)
    {
        descriptor.ready();
    }
}

void CLzcResourceLoader::ConfigureResources(
    ResourceReadyFn policeCareerIconReady,
    ResourcePrepareFn policeFrontendPrepare,
    ResourceReadyFn policeFrontendReady
)
{
    m_descriptors[static_cast<std::size_t>(EResource::PoliceHud)] = {
        "police_hud",
        kPoliceHudArchive,
        kInGameArchive,
        EFormat::Jdlz,
        true,
        true,
        kInGamePhase,
        kCompressedMemoryClass,
        nullptr,
        nullptr,
    };
    m_descriptors[static_cast<std::size_t>(EResource::PoliceCareerIcon)] = {
        "police_career_icon",
        kPoliceCareerIconPack,
        kFrontEndArchive,
        EFormat::TexturePack,
        false,
        true,
        kGlobalPhase,
        kGlobalMemoryClass,
        nullptr,
        policeCareerIconReady,
    };
    m_descriptors[static_cast<std::size_t>(EResource::PoliceFrontend)] = {
        "police_frontend",
        kPoliceFrontendArchive,
        kFrontEndArchive,
        EFormat::Jdlz,
        true,
        false,
        0u,
        0u,
        policeFrontendPrepare,
        policeFrontendReady,
    };
    for (std::size_t index = 0; index < kResourceCount; ++index)
    {
        m_runtime[index].owner = this;
        m_runtime[index].index = index;
    }
}

void CLzcResourceLoader::QueueFollowers(const char* nativePath, std::uint32_t phase, std::uint32_t memoryClass)
{
    if (!nativePath)
    {
        return;
    }
    for (std::size_t index = 0; index < kResourceCount; ++index)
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
    if (!m_installed || index >= kResourceCount || !m_createOriginal || !m_startResourceFile)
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
        Log(line);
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
    if (!ValidateResource(descriptor))
    {
        InterlockedExchange(&runtime.state, static_cast<long>(EState::Idle));
        if (!runtime.missingLogged)
        {
            static constexpr std::size_t kLineCapacity = 256;
            char line[kLineCapacity]{};
            wsprintfA(line, "resource '%s' missing or invalid at %s", descriptor.id, descriptor.path);
            Log(line);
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
        Log(line);
        return false;
    }

    const std::uint32_t phase = descriptor.inheritParentContext && !explicitRequest
                                    ? inheritedPhase
                                    : descriptor.explicitPhase;
    const std::uint32_t memoryClass = descriptor.inheritParentContext && !explicitRequest
                                          ? inheritedMemoryClass
                                          : descriptor.explicitMemoryClass;
    void* resource = CreateOriginal(descriptor.path, phase, memoryClass, 0u, 0u);
    if (!resource)
    {
        InterlockedExchange(&runtime.state, static_cast<long>(EState::Failed));
        if (descriptor.ready)
        {
            descriptor.ready();
        }
        static constexpr std::size_t kLineCapacity = 192;
        char line[kLineCapacity]{};
        wsprintfA(line, "resource '%s' native allocation failed", descriptor.id);
        Log(line);
        return false;
    }
    runtime.resource = resource;
    InterlockedExchange(&runtime.state, static_cast<long>(EState::Queued));
    m_startResourceFile(resource, &OnResourceReady, &runtime);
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
    Log(line);
    return true;
}

bool CLzcResourceLoader::IsReady(EResource resource) const
{
    return m_runtime[static_cast<std::size_t>(resource)].state == static_cast<long>(EState::Ready);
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

void* CLzcResourceLoader::CreateOriginal(
    const char* path,
    std::uint32_t phase,
    std::uint32_t memoryClass,
    std::uint32_t fileOffset,
    std::uint32_t sizeOverride
) const
{
    return m_createOriginal ? m_createOriginal(path, phase, memoryClass, fileOffset, sizeOverride) : nullptr;
}

void CLzcResourceLoader::Log(const char* message) const
{
    if (m_log && message)
    {
        m_log(message);
    }
}

CLzcResourceLoader* CLzcResourceLoader::s_instance = nullptr;
} // namespace cpa
