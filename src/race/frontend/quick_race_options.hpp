#pragma once

#include "platform/calling_conventions.hpp"
#include "platform/mw05/quick_race_options.hpp"

#include <array>

namespace cpa::nfs
{
// Adds one native toggle row. The stock screen owns allocation, scrolling,
// mouse hit testing and destruction; no screen/node is retained by the mod.
class CQuickRaceOptions final
{
public:
    struct Callbacks
    {
        void (*toggle)() = nullptr;
        void (*text)(const char*& label, const char*& value) = nullptr;
    };

    bool Install(const Callbacks& callbacks);

private:
    static void CPA_FASTCALL Select(void* screen, void*, int index);
    static void CPA_FASTCALL React(void* option, void*, const char* package, std::uint32_t message);
    static void CPA_FASTCALL Refresh(void* option, void*);

    static CQuickRaceOptions* s_instance;
    std::array<std::uintptr_t, mw05::quick_race_options::VirtualCount> m_vtable{};
    Callbacks m_callbacks{};
    bool m_installed = false;
};
} // namespace cpa::nfs
