#include "nfs/race_results.hpp"

#include "core/calling_conventions.hpp"
#include "core/function_detour.hpp"

namespace cpa::nfs
{
namespace
{
// Verified against speed.exe SHA256
// 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
// 5A19C0 refreshes the PostRace_Results table. Constructor 5A709D and
// notify calls 5A7377/5A73B0/5A73E3 pass only ECX; epilogue 5A1C79 is
// pop edi; pop esi; ret. Page 0 at +1E4 selects standings (5964A0).
FunctionDetour refresh;
void (*onStandingsRefreshed)() = nullptr;

void CPA_FASTCALL Refresh(void* screen, void*)
{
    reinterpret_cast<void(CPA_THISCALL*)(void*)>(refresh.trampoline)(screen);
    if (!onStandingsRefreshed || !GameMemory::IsReadable(screen, 0x1E8)) return;
    const auto* bytes = static_cast<const unsigned char*>(screen);
    const auto* name = *reinterpret_cast<const char* const*>(bytes + 0x10);
    constexpr char package[] = "PostRace_Results.fng";
    if (GameMemory::IsReadable(name, sizeof(package)) && !lstrcmpiA(name, package) &&
        *reinterpret_cast<const int*>(bytes + 0x1E4) == 0)
        onStandingsRefreshed();
}
}

bool InstallRaceResultsPresentation(void (*callback)())
{
    if (refresh.address) return onStandingsRefreshed == callback;
    if (!callback) return false;
    // Three complete instructions, no relative operands in the trampoline.
    constexpr std::uint8_t prologue[] = {0x56, 0x8B, 0xF1, 0x8B, 0x86, 0xCC, 0x01, 0x00, 0x00};
    onStandingsRefreshed = callback;
    if (refresh.Attach(0x005A19C0u, reinterpret_cast<const void*>(&Refresh), prologue, sizeof(prologue)))
        return true;
    onStandingsRefreshed = nullptr;
    return false;
}
}
