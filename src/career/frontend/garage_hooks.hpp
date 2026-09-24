#pragma once
#include "platform/function_detour.hpp"

namespace cpa::hooks
{
class GarageHooks final
{
public:
    bool Install(
        void (*logger)(const char*),
        const void* listCallback,
        const void* smsCallback,
        const void* languageCallback,
        std::uint32_t mailboxLastId
    );
    FunctionDetour listHook, smsHook, languageHook;

private:
    bool m_installed = false;
};
}
