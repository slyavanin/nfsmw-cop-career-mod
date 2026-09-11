#pragma once

#include <cstddef>
#include <cstdint>

namespace game {

namespace feng_message {
inline constexpr std::uint32_t ButtonPressed = 0x0C407210u;
inline constexpr std::uint32_t PadAccept = 0x406415E3u;
inline constexpr std::uint32_t PadBack = 0x911AB364u;
inline constexpr std::uint32_t PadUp = 0x72619778u;
inline constexpr std::uint32_t PadLeft = 0x9120409Eu;
inline constexpr std::uint32_t PadRight = 0xB5971BF1u;
inline constexpr std::uint32_t PadButton0 = 0xC519BFBFu;
inline constexpr std::uint32_t PadButton4 = 0xC519BFC3u;
inline constexpr std::uint32_t PadButton5 = 0xC519BFC4u;
inline constexpr std::uint32_t ExitComplete = 0xE1FDE1D1u;
}  // namespace feng_message

namespace frontend_mode {
inline constexpr std::uint32_t MainMenuSubA = 0x001u;
inline constexpr std::uint32_t ChallengeSeries = 0x002u;
inline constexpr std::uint32_t MainMenuSubB = 0x004u;
inline constexpr std::uint32_t MemoryCard = 0x008u;
inline constexpr std::uint32_t MainMenuSubC = 0x010u;
inline constexpr std::uint32_t MyCars = 0x020u;
inline constexpr std::uint32_t LanServerSelect = 0x040u;
inline constexpr std::uint32_t ProfileManager = 0x080u;
inline constexpr std::uint32_t MainMenuSubOnline = 0x100u;
inline constexpr std::uint32_t StockMask = 0x1FFu;
}  // namespace frontend_mode

namespace vehicle_light {
// VehicleFX::LightID mask used by stock AICopCar code. Native call paths at
// 0x00423448 and 0x00409842 pass the combined 0x7000 mask to IVehicle slots
// 40/41. Keeping the individual bits public also permits per-channel control.
inline constexpr std::uint32_t PoliceRed = 0x1000u;
inline constexpr std::uint32_t PoliceBlue = 0x2000u;
inline constexpr std::uint32_t PoliceCentre = 0x4000u;
inline constexpr std::uint32_t PoliceAll =
    PoliceRed | PoliceBlue | PoliceCentre;
}  // namespace vehicle_light

namespace vehicle_stop {
// IVehicle::ForceStopType flags. The native offender-busted path passes
// ForceStop. InputPlayer at 0x0068CFE0 consumes InstantStop; AI driving tasks
// need a separate physics override and cannot rely on these flags alone.
inline constexpr std::uint32_t ForceStop = 1u;
inline constexpr std::uint32_t InstantStop = 2u;
inline constexpr std::uint32_t ArrestedFreeRoam =
    ForceStop | InstantStop;
}  // namespace vehicle_stop

namespace sound_control_flag {
inline constexpr std::uint32_t PauseMenu = 0x02u;
}  // namespace sound_control_flag

}  // namespace game
