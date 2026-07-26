#include "core/game_memory.hpp"

#include "nfs/game_memory.hpp"

namespace cpa {
namespace {

std::uintptr_t g_mainImageBase = 0;

}  // namespace

void InitializeGameMemory(HMODULE executable) {
    g_mainImageBase = reinterpret_cast<std::uintptr_t>(executable);
}

std::uintptr_t MainImageBase() {
    return g_mainImageBase;
}

std::uintptr_t Rebase(std::uintptr_t preferredAddress) {
    return g_mainImageBase +
        (preferredAddress - game::address::PreferredImageBase);
}

bool IsReadable(const void* address, std::size_t size) {
    if (!address || size == 0) return false;
    MEMORY_BASIC_INFORMATION region{};
    if (!VirtualQuery(address, &region, sizeof(region))) return false;
    if (region.State != MEM_COMMIT) return false;
    if ((region.Protect & PAGE_GUARD) ||
        (region.Protect & PAGE_NOACCESS)) {
        return false;
    }

    const auto begin = reinterpret_cast<std::uintptr_t>(address);
    const auto end = begin + size;
    const auto regionEnd =
        reinterpret_cast<std::uintptr_t>(region.BaseAddress) +
        region.RegionSize;
    return end >= begin && end <= regionEnd;
}

bool IsExecutableProtection(DWORD protection) {
    const DWORD value = protection & 0xFFu;
    return value == PAGE_EXECUTE ||
           value == PAGE_EXECUTE_READ ||
           value == PAGE_EXECUTE_READWRITE ||
           value == PAGE_EXECUTE_WRITECOPY;
}

bool IsExecutableAddress(const void* address) {
    MEMORY_BASIC_INFORMATION region{};
    return address &&
           VirtualQuery(address, &region, sizeof(region)) &&
           region.State == MEM_COMMIT &&
           IsExecutableProtection(region.Protect);
}

std::size_t MainImageSize() {
    auto* image = reinterpret_cast<std::uint8_t*>(g_mainImageBase);
    if (!IsReadable(image, sizeof(IMAGE_DOS_HEADER))) return 0;
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0) {
        return 0;
    }
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(
        image + dos->e_lfanew);
    if (!IsReadable(nt, sizeof(*nt)) ||
        nt->Signature != IMAGE_NT_SIGNATURE) {
        return 0;
    }
    return nt->OptionalHeader.SizeOfImage;
}

bool IsExternalExecutableAddress(const void* address) {
    if (!IsExecutableAddress(address)) return false;
    const std::size_t imageSize = MainImageSize();
    const auto value = reinterpret_cast<std::uintptr_t>(address);
    return imageSize &&
        (value < g_mainImageBase ||
         value >= g_mainImageBase + imageSize);
}

}  // namespace cpa
