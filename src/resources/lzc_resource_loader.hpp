#pragma once

#include <cstdint>

#include "core/calling_conventions.hpp"

namespace cpa {

// Guarded adapter over speed.exe's ResourceFile factory. The custom HUD
// archive enters the same native scheduler as InGameB; decompression and
// bChunk/FNG registration remain entirely game-owned.
class CLzcResourceLoader final {
public:
    using LogFn = void (*)(const char*);
    using PoliceCareerIconReadyFn = void (*)();

    bool Install(
        LogFn log,
        PoliceCareerIconReadyFn policeCareerIconReady = nullptr);
    bool EnsurePoliceHudQueued();
    bool EnsurePoliceCareerIconQueued();
    bool IsPoliceHudReady() const;
    bool IsPoliceCareerIconReady() const;

private:
    using CreateResourceFileFn =
        void*(CPA_CDECL*)(
            const char*, std::uint32_t, std::uint32_t,
            std::uint32_t, std::uint32_t);
    using ResourceReadyFn = void(CPA_CDECL*)(void*);
    using StartResourceFileFn =
        void(CPA_THISCALL*)(void*, ResourceReadyFn, void*);

    enum class State : long {
        Idle = 0,
        Queueing = 1,
        Queued = 2,
        Ready = 3,
        Failed = 4,
    };

    static void* CPA_CDECL HookCreateResourceFile(
        const char* path,
        std::uint32_t phase,
        std::uint32_t memoryClass,
        std::uint32_t fileOffset,
        std::uint32_t sizeOverride);
    static void CPA_CDECL OnPoliceHudResourceReady(void* context);
    static void CPA_CDECL OnPoliceCareerIconResourceReady(void* context);

    void* CreateOriginal(
        const char* path,
        std::uint32_t phase,
        std::uint32_t memoryClass,
        std::uint32_t fileOffset,
        std::uint32_t sizeOverride) const;
    bool QueuePoliceHud(std::uint32_t phase, std::uint32_t memoryClass);
    bool QueuePoliceCareerIcon(
        std::uint32_t phase, std::uint32_t memoryClass);
    bool ValidateArchive(const char* path) const;
    bool ValidateTexturePack(const char* path) const;
    void Log(const char* message) const;

    static CLzcResourceLoader* s_instance;

    LogFn m_log = nullptr;
    PoliceCareerIconReadyFn m_policeCareerIconReady = nullptr;
    CreateResourceFileFn m_createOriginal = nullptr;
    StartResourceFileFn m_startResourceFile = nullptr;
    void* m_trampoline = nullptr;
    void* m_policeHudResource = nullptr;
    void* m_policeCareerIconResource = nullptr;
    volatile long m_state = static_cast<long>(State::Idle);
    volatile long m_policeCareerIconState =
        static_cast<long>(State::Idle);
    bool m_missingArchiveLogged = false;
    bool m_missingPoliceCareerIconLogged = false;
    bool m_installed = false;
};

}  // namespace cpa
