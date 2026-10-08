#include "platform/game_memory.hpp"
#include "game/game.hpp"
#include "platform/platform_constants.hpp"

#include <cstring>

#include "platform/mw05/native.hpp"

namespace cpa
{
void GameMemory::Initialize(HMODULE executable)
{
    GetInstance().imageBase_ = reinterpret_cast<std::uintptr_t>(executable);
}

std::uintptr_t GameMemory::GetImageBase()
{
    return GetInstance().imageBase_;
}

std::size_t GameMemory::GetImageSize()
{
    auto* image = reinterpret_cast<std::uint8_t*>(GetImageBase());
    if (!IsReadable(image, sizeof(IMAGE_DOS_HEADER)))
    {
        return 0;
    }
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0)
    {
        return 0;
    }
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(image + dos->e_lfanew);
    if (!IsReadable(nt, sizeof(*nt)) || nt->Signature != IMAGE_NT_SIGNATURE)
    {
        return 0;
    }
    return nt->OptionalHeader.SizeOfImage;
}

std::uintptr_t GameMemory::Rebase(std::uintptr_t preferredAddress)
{
    return GetImageBase() + (preferredAddress - game::address::PreferredImageBase);
}

bool GameMemory::IsReadable(const void* address, std::size_t size)
{
    if (!address || size == 0)
    {
        return false;
    }
    MEMORY_BASIC_INFORMATION region{};
    if (!VirtualQuery(address, &region, sizeof(region)))
    {
        return false;
    }
    if (region.State != MEM_COMMIT)
    {
        return false;
    }
    if ((region.Protect & PAGE_GUARD) || (region.Protect & PAGE_NOACCESS))
    {
        return false;
    }

    const auto begin = reinterpret_cast<std::uintptr_t>(address);
    const auto end = begin + size;
    const auto regionEnd = reinterpret_cast<std::uintptr_t>(region.BaseAddress) + region.RegionSize;
    return end >= begin && end <= regionEnd;
}

bool GameMemory::IsExecutableProtection(DWORD protection)
{
    const DWORD value = protection & platform::PageProtectionMask;
    return value == PAGE_EXECUTE || value == PAGE_EXECUTE_READ || value == PAGE_EXECUTE_READWRITE || value ==
           PAGE_EXECUTE_WRITECOPY;
}

bool GameMemory::IsExecutableAddress(const void* address)
{
    MEMORY_BASIC_INFORMATION region{};
    return address && VirtualQuery(address, &region, sizeof(region)) && region.State == MEM_COMMIT
        && !(region.Protect & (PAGE_GUARD | PAGE_NOACCESS)) && IsExecutableProtection(region.Protect);
}

bool GameMemory::IsExternalExecutableAddress(const void* address)
{
    if (!IsExecutableAddress(address))
    {
        return false;
    }
    const std::size_t imageSize = GetImageSize();
    const auto value = reinterpret_cast<std::uintptr_t>(address);
    const auto imageBase = GetImageBase();
    return imageSize && (value < imageBase || value >= imageBase + imageSize);
}

bool GameMemory::MatchesBytes(const void* address, const std::uint8_t* expected, std::size_t size)
{
    return expected && IsReadable(address, size) && std::memcmp(address, expected, size) == 0;
}

bool GameMemory::MatchesCode(std::uintptr_t preferredAddress, const std::uint8_t* expected, std::size_t size)
{
    const auto* address = reinterpret_cast<const void*>(Rebase(preferredAddress));
    return expected && size > 0 && IsExecutableAddress(address) && MatchesBytes(address, expected, size);
}

GameMemory& GameMemory::GetInstance()
{
    return *g_pGame->pPlatform->pMemory;
}
} // namespace cpa
