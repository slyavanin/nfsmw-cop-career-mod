#include "nfs/game.hpp"
#include "core/game_memory.hpp"

namespace cpa
{
namespace
{
// Constructors initialize only plugin-owned state and never touch speed.exe.
// Native calls begin after GameMemory::Initialize in the runtime startup path.
CGame gameInstance;
}

CGame* const g_pGame = &gameInstance;

nfs::ISimableView CGame::GetPlayer() const
{
    return GameMemory::ImageBase() ? nfs::ISimableView::GetPlayer() : nfs::ISimableView{};
}

nfs::GRaceStatusView CGame::GetRaceStatus() const
{
    return GameMemory::ImageBase() ? nfs::GRaceStatusView::Get() : nfs::GRaceStatusView{};
}

nfs::ActiveVehicleAudioList CGame::GetVehicleAudio() const
{
    return GameMemory::ImageBase() ? nfs::ActiveVehicleAudioList::Get() : nfs::ActiveVehicleAudioList{};
}
} // namespace cpa
