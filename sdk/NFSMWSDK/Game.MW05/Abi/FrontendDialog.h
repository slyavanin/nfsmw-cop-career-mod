#pragma once
#include <cstdint>
#include <cstddef>

namespace NFSMWSDK::MW05::abi
{
struct FrontendDialog final
{
    static constexpr std::uint8_t CreateYesNoDialogSignature[] = {
        0x8B,
        0x4C,
        0x24,
        0x28,
        0x8B,
        0x54,
        0x24,
        0x24,
        0x8D,
        0x44,
        0x24,
        0x2C
    };

    static constexpr std::uint32_t OkLanguage = 0x417B2601u;
    static constexpr std::uintptr_t CurrentRequest = 0x008F5360u;
    static constexpr std::uint32_t Body = 0x1E2640FAu;
};
} // namespace NFSMWSDK::MW05::abi
