#include "resources/lzc_resource_loader.hpp"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/game_memory.hpp"
#include "nfs/executable_profile.hpp"
#include "nfs/game_memory.hpp"

namespace cpa {
namespace {

constexpr char kInGameArchive[] = "GLOBAL\\INGAMEB.LZC";
constexpr char kFrontEndArchive[] = "FRONTEND\\FRONTB.LZC";
constexpr char kPoliceHudArchive[] = "GLOBAL\\CopPlayerHUD.lzc";
constexpr char kPoliceCareerIconPack[] =
    "FRONTEND\\PoliceCareerIcon.bin";
// Texture-only packs use the same global loading class as the game's stock
// global TPK path (also used by TexWizard), not FrontB's compressed phase.
constexpr std::uint32_t kGlobalTexturePhase = 1u;
// Raw standalone TPKs use the normal global texture memory class. This makes
// the native loader publish their pixel payload, rather than merely exposing
// an unloaded descriptor from a compressed ResourceFile.
constexpr std::uint32_t kGlobalTextureMemoryClass = 0u;
constexpr std::uint32_t kInGamePhase = 3u;
constexpr std::uint32_t kCompressedResourceMemoryClass = 9u;
constexpr std::size_t kJdlzHeaderSize = 0x10u;

std::uint32_t ReadU32(const std::uint8_t* bytes) {
    std::uint32_t value = 0;
    std::memcpy(&value, bytes, sizeof(value));
    return value;
}

}  // namespace

CLzcResourceLoader* CLzcResourceLoader::s_instance = nullptr;

bool CLzcResourceLoader::Install(
    LogFn log,
    PoliceCareerIconReadyFn policeCareerIconReady) {
    m_policeCareerIconReady = policeCareerIconReady;
    if (m_installed) return true;
    m_log = log;

    auto* target = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(game::address::function::CreateResourceFile));
    constexpr std::size_t stolenSize =
        sizeof(profile::kExpectedCreateResourceFilePrologue);
    if (!GameMemory::IsReadable(target, stolenSize) ||
        std::memcmp(
            target,
            profile::kExpectedCreateResourceFilePrologue,
            stolenSize) != 0) {
        Log(
            "ResourceFile factory signature mismatch; "
            "standalone CopPlayerHUD.lzc loading disabled");
        return false;
    }

    auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr,
        stolenSize + 5u,
        MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE));
    if (!trampoline) {
        Log("could not allocate ResourceFile factory trampoline");
        return false;
    }
    std::memcpy(trampoline, target, stolenSize);
    trampoline[stolenSize] = 0xE9;
    const auto jumpBack = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(target + stolenSize) -
        reinterpret_cast<std::intptr_t>(trampoline + stolenSize + 5u));
    std::memcpy(
        trampoline + stolenSize + 1u,
        &jumpBack,
        sizeof(jumpBack));

    const auto start = reinterpret_cast<StartResourceFileFn>(
        GameMemory::Rebase(game::address::function::StartResourceFile));
    if (!GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(start)) ||
        !GameMemory::IsReadable(
            reinterpret_cast<const void*>(start),
            sizeof(profile::kExpectedStartResourceFilePrologue)) ||
        std::memcmp(
            reinterpret_cast<const void*>(start),
            profile::kExpectedStartResourceFilePrologue,
            sizeof(profile::kExpectedStartResourceFilePrologue)) != 0) {
        VirtualFree(trampoline, 0, MEM_RELEASE);
        Log("ResourceFile start method unavailable");
        return false;
    }

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            target,
            stolenSize,
            PAGE_EXECUTE_READWRITE,
            &oldProtect)) {
        VirtualFree(trampoline, 0, MEM_RELEASE);
        Log("could not make ResourceFile factory writable");
        return false;
    }

    m_trampoline = trampoline;
    m_createOriginal = reinterpret_cast<CreateResourceFileFn>(trampoline);
    m_startResourceFile = start;
    s_instance = this;

    target[0] = 0xE9;
    const auto jumpToHook = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(&HookCreateResourceFile) -
        reinterpret_cast<std::intptr_t>(target + 5u));
    std::memcpy(target + 1u, &jumpToHook, sizeof(jumpToHook));
    for (std::size_t index = 5u; index < stolenSize; ++index) {
        target[index] = 0x90;
    }

    DWORD ignored = 0;
    VirtualProtect(target, stolenSize, oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), target, stolenSize);
    m_installed = true;
    Log(
        "native ResourceFile factory hook installed; "
        "CopPlayerHUD.lzc will join the InGameB load phase");
    return true;
}

bool CLzcResourceLoader::ValidateArchive(const char* path) const {
    if (!path || !*path) return false;
    WIN32_FILE_ATTRIBUTE_DATA attributes{};
    if (!GetFileAttributesExA(
            path,
            GetFileExInfoStandard,
            &attributes) ||
        (attributes.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 ||
        attributes.nFileSizeHigh != 0 ||
        attributes.nFileSizeLow < kJdlzHeaderSize) {
        return false;
    }

    HANDLE file = CreateFileA(
        path,
        GENERIC_READ,
        FILE_SHARE_READ,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;

    std::uint8_t header[kJdlzHeaderSize]{};
    DWORD bytesRead = 0;
    const bool read =
        ReadFile(
            file,
            header,
            static_cast<DWORD>(sizeof(header)),
            &bytesRead,
            nullptr) != FALSE;
    CloseHandle(file);
    if (!read || bytesRead != sizeof(header)) return false;

    return std::memcmp(header, "JDLZ", 4u) == 0 &&
        header[4] == 2u &&
        header[5] == kJdlzHeaderSize &&
        ReadU32(header + 8u) >= 8u &&
        ReadU32(header + 12u) == attributes.nFileSizeLow;
}

bool CLzcResourceLoader::ValidateTexturePack(const char* path) const {
    if (!path || !*path) return false;
    WIN32_FILE_ATTRIBUTE_DATA attributes{};
    if (!GetFileAttributesExA(
            path,
            GetFileExInfoStandard,
            &attributes) ||
        (attributes.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 ||
        attributes.nFileSizeHigh != 0 ||
        attributes.nFileSizeLow < 8u) {
        return false;
    }

    HANDLE file = CreateFileA(
        path,
        GENERIC_READ,
        FILE_SHARE_READ,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;

    std::uint8_t header[8]{};
    DWORD bytesRead = 0;
    const bool read = ReadFile(
        file,
        header,
        static_cast<DWORD>(sizeof(header)),
        &bytesRead,
        nullptr) != FALSE;
    CloseHandle(file);
    if (!read || bytesRead != sizeof(header)) return false;

    // EA bChunk 0xB3300000 is the root of a Most Wanted texture pack. The
    // stored payload length excludes the eight-byte bChunk header.
    return ReadU32(header) == 0xB3300000u &&
        ReadU32(header + 4u) + 8u == attributes.nFileSizeLow;
}

void* CLzcResourceLoader::CreateOriginal(
    const char* path,
    std::uint32_t phase,
    std::uint32_t memoryClass,
    std::uint32_t fileOffset,
    std::uint32_t sizeOverride) const {
    return m_createOriginal
        ? m_createOriginal(
              path,
              phase,
              memoryClass,
              fileOffset,
              sizeOverride)
        : nullptr;
}

bool CLzcResourceLoader::QueuePoliceHud(
    std::uint32_t phase,
    std::uint32_t memoryClass) {
    if (!m_installed || !m_createOriginal || !m_startResourceFile) {
        return false;
    }
    if (InterlockedCompareExchange(
            &m_state,
            static_cast<long>(State::Queueing),
            static_cast<long>(State::Idle)) !=
        static_cast<long>(State::Idle)) {
        return m_state == static_cast<long>(State::Queued) ||
            m_state == static_cast<long>(State::Ready);
    }

    if (!ValidateArchive(kPoliceHudArchive)) {
        InterlockedExchange(&m_state, static_cast<long>(State::Idle));
        if (!m_missingArchiveLogged) {
            Log(
                "GLOBAL\\CopPlayerHUD.lzc is missing or invalid; "
                "custom police HUD resource not queued");
            m_missingArchiveLogged = true;
        }
        return false;
    }

    void* resource = CreateOriginal(
        kPoliceHudArchive,
        phase,
        memoryClass,
        0u,
        0u);
    if (!resource) {
        InterlockedExchange(&m_state, static_cast<long>(State::Failed));
        Log("native ResourceFile allocation failed for CopPlayerHUD.lzc");
        return false;
    }

    m_policeHudResource = resource;
    InterlockedExchange(&m_state, static_cast<long>(State::Queued));
    m_startResourceFile(
        resource,
        &OnPoliceHudResourceReady,
        this);
    Log("GLOBAL\\CopPlayerHUD.lzc queued with native ResourceFile scheduler");
    return true;
}

bool CLzcResourceLoader::QueuePoliceCareerIcon(
    std::uint32_t phase,
    std::uint32_t memoryClass) {
    if (!m_installed || !m_createOriginal || !m_startResourceFile) {
        return false;
    }
    if (InterlockedCompareExchange(
            &m_policeCareerIconState,
            static_cast<long>(State::Queueing),
            static_cast<long>(State::Idle)) !=
        static_cast<long>(State::Idle)) {
        return m_policeCareerIconState ==
                static_cast<long>(State::Queued) ||
            m_policeCareerIconState == static_cast<long>(State::Ready);
    }

    if (!ValidateTexturePack(kPoliceCareerIconPack)) {
        InterlockedExchange(
            &m_policeCareerIconState,
            static_cast<long>(State::Idle));
        if (!m_missingPoliceCareerIconLogged) {
            Log(
                "FRONTEND\\PoliceCareerIcon.bin is missing or invalid; "
                "Police Career menu texture not queued");
            m_missingPoliceCareerIconLogged = true;
        }
        return false;
    }

    void* resource = CreateOriginal(
        kPoliceCareerIconPack,
        phase,
        memoryClass,
        0u,
        0u);
    if (!resource) {
        InterlockedExchange(
            &m_policeCareerIconState,
            static_cast<long>(State::Failed));
        Log("native ResourceFile allocation failed for PoliceCareerIcon.bin");
        return false;
    }

    m_policeCareerIconResource = resource;
    InterlockedExchange(
        &m_policeCareerIconState,
        static_cast<long>(State::Queued));
    m_startResourceFile(
        resource,
        &OnPoliceCareerIconResourceReady,
        this);
    Log(
        "FRONTEND\\PoliceCareerIcon.bin queued with native "
        "ResourceFile scheduler");
    return true;
}

bool CLzcResourceLoader::EnsurePoliceHudQueued() {
    return QueuePoliceHud(
        kInGamePhase,
        kCompressedResourceMemoryClass);
}

bool CLzcResourceLoader::EnsurePoliceCareerIconQueued() {
    return QueuePoliceCareerIcon(
        kGlobalTexturePhase,
        kGlobalTextureMemoryClass);
}

bool CLzcResourceLoader::IsPoliceHudReady() const {
    return m_state == static_cast<long>(State::Ready);
}

bool CLzcResourceLoader::IsPoliceCareerIconReady() const {
    return m_policeCareerIconState == static_cast<long>(State::Ready);
}

void* CPA_CDECL CLzcResourceLoader::HookCreateResourceFile(
    const char* path,
    std::uint32_t phase,
    std::uint32_t memoryClass,
    std::uint32_t fileOffset,
    std::uint32_t sizeOverride) {
    CLzcResourceLoader* loader = s_instance;
    if (!loader) return nullptr;

    void* resource = loader->CreateOriginal(
        path,
        phase,
        memoryClass,
        fileOffset,
        sizeOverride);
    if (resource && path && lstrcmpiA(path, kInGameArchive) == 0) {
        loader->QueuePoliceHud(phase, memoryClass);
    }
    if (resource && path && lstrcmpiA(path, kFrontEndArchive) == 0) {
        // FrontB itself is compressed and therefore uses memory class 9.
        // The standalone icon is a raw TPK and must never inherit that class.
        loader->QueuePoliceCareerIcon(
            kGlobalTexturePhase,
            kGlobalTextureMemoryClass);
    }
    return resource;
}

void CPA_CDECL CLzcResourceLoader::OnPoliceCareerIconResourceReady(
    void* context) {
    auto* loader = static_cast<CLzcResourceLoader*>(context);
    if (!loader) return;
    InterlockedExchange(
        &loader->m_policeCareerIconState,
        static_cast<long>(State::Ready));
    loader->Log(
        "PoliceCareerIcon.bin ResourceFile completion received");
    if (loader->m_policeCareerIconReady) {
        loader->m_policeCareerIconReady();
    }
}

void CPA_CDECL CLzcResourceLoader::OnPoliceHudResourceReady(void* context) {
    auto* loader = static_cast<CLzcResourceLoader*>(context);
    if (!loader) return;
    InterlockedExchange(
        &loader->m_state,
        static_cast<long>(State::Ready));
    loader->Log(
        "CopPlayerHUD.lzc decompressed; FNG bChunk registered by speed.exe");
}

void CLzcResourceLoader::Log(const char* message) const {
    if (m_log && message) m_log(message);
}

}  // namespace cpa
