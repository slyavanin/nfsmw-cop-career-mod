#pragma once
#include "platform/borrowed_sources.hpp"

#include <cstdint>
#include <atomic>

namespace cpa::nfs
{
// Native language operations. Applications choose texts and fallback languages.
class CGameLanguage final
{
public:
    CGameLanguage() = default;
    CGameLanguage(const CGameLanguage&) = delete;
    CGameLanguage& operator=(const CGameLanguage&) = delete;
    // true means handled, including an explicitly absent (null) string.
    // Returned text is borrowed; the provider owns its storage.
    using TextSource = bool (*)(void* owner, std::uint32_t key, const char*& text);
    bool AddTextSource(TextSource source, void* owner);

    void RemoveTextSource(void* owner)
    {
        m_sources.Remove(owner);
    }

    const char* FindText(std::uint32_t hash, void* nativeContext = nullptr) const;

    void SetOriginalLookup(const void* original)
    {
        m_originalLookup = original;
    }

    const char* FindNativeText(std::uint32_t hash);
    static std::uint32_t HashKey(const char* name);
    bool IsLanguage(std::uint32_t language) const;
    // Encode using the live frontend character map. The caller owns the buffer
    // and chooses fallback text. Returns false when the native path is unavailable.
    bool EncodeText(const wchar_t* text, char* buffer, int capacity) const;

private:
    std::atomic<const void*> m_originalLookup{nullptr};
    BorrowedSources<TextSource> m_sources;
};
} // namespace cpa::nfs
