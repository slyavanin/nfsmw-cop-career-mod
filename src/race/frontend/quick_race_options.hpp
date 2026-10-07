#pragma once

#include "platform/calling_conventions.hpp"
namespace cpa::nfs
{
// Hooks native Quick Race option setup; delegates custom row creation to the
// supplied callback before stock selection. Does not retain screen pointers.
class CQuickRaceOptions final
{
public:
    // Called during native option setup, before selection and layout.
    bool Install(void (*populate)(void* screen));

private:
    static void CPA_FASTCALL Select(void* screen, void*, int index);

    static CQuickRaceOptions* s_instance;
    void (*m_populate)(void* screen) = nullptr;
    bool m_installed = false;
};
} // namespace cpa::nfs
