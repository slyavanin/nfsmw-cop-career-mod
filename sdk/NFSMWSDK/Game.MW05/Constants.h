#pragma once

#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05
{
namespace car_model_attribute
{
inline constexpr std::uint32_t PvehicleClass = 0x4A97EC8Fu;
inline constexpr std::uint32_t FrontendReference = 0x85885722u;
} // namespace car_model_attribute

namespace world_collision
{
inline constexpr std::uint32_t VisibilityMask = 3;
inline constexpr int VisibilityQueryMode = 2;
inline constexpr float DriverHeightMeters = 1.0f;
inline constexpr std::size_t SegmentFloatCount = 8;
inline constexpr std::size_t QueryWordCount = 2;
} // namespace world_collision

namespace race_context
{
inline constexpr int Career = 2;
} // namespace race_context

namespace car_sfx_key
{
inline constexpr unsigned ChannelBits = 5;
inline constexpr unsigned ComponentBits = 7;
inline constexpr unsigned ReservedBits = 4;
} // namespace car_sfx_key

namespace music_flow
{
inline constexpr int TrackCount = 4;
inline constexpr int SlotCount = 4;
} // namespace music_flow

namespace garage_widget
{
inline constexpr std::uint32_t HeatGroup = 0xF2492598u;
inline constexpr std::uint32_t ImpoundGroup = 0x75721326u;
inline constexpr std::uint32_t FinesLabel = 0x9D974DF3u;
inline constexpr std::uint32_t FinesValue = 0x7044A5A4u;
inline constexpr std::uint32_t BountyLabel = 0x72E7EA88u;
inline constexpr std::uint32_t BountyValue = 0x322B18F9u;
inline constexpr std::uint32_t DealerPrice = 0x20C83C31u;
inline constexpr std::uint32_t DealerUnlockText = 0x2D25B2C4u;
} // namespace garage_widget

namespace vehicle_parameter
{
inline constexpr int RacerDriverClass = 3;
inline constexpr std::uint32_t SnapToGroundAndCalculatePerformance = 10;
inline constexpr std::uint32_t Name = 0xA6B47FAC;
} // namespace vehicle_parameter

namespace sound_ai
{
inline constexpr float MaximumHeat = 10.0f;
inline constexpr float MilesPerHourPerMeterPerSecond = 2.2369363f;
inline constexpr int SetupExchangeState = 2;
inline constexpr int SetupTerminalState = 999;
inline constexpr std::uint32_t PerpetratorAttributeClass = car_model_attribute::PvehicleClass;
inline constexpr std::uint32_t RecoveryFlags = 0x1200u;
} // namespace sound_ai
namespace dialog
{
inline constexpr std::uint32_t YesLanguageHash = 0x70E01038u;
inline constexpr std::uint32_t NoLanguageHash = 0x417B25E4u;
} // namespace dialog

namespace hud
{
inline constexpr std::uint32_t GenericMessageIcon = 0x8AB83EDBu;
inline constexpr std::uint32_t PursuitBountyText = 0x875E92EBu;
inline constexpr std::uint32_t ResourceCategory = 0x68u;
} // namespace hud

namespace car_record
{
inline constexpr std::uint32_t InvalidKey = 0xFFFFFFFFu;
inline constexpr std::uint8_t InvalidIndex = 0xFFu;
} // namespace car_record
namespace frontend_language
{
inline constexpr std::uint32_t Russian = 13u;
inline constexpr int TerminatorReserve = 2;
} // namespace frontend_language
namespace string_hash
{
inline constexpr std::uint32_t InitialValue = 0xFFFFFFFFu;
inline constexpr std::uint32_t Multiplier = 33u;
} // namespace string_hash

namespace feng_message
{
inline constexpr std::uint32_t SellCar = 0xA46253BAu;
inline constexpr std::uint32_t CarSelectPrevious = 0xD05FC3A3u;
inline constexpr std::uint32_t CarSelectNext = 0xB1EE867Du;

inline constexpr std::uint32_t ButtonPressed = 0x0C407210u;
inline constexpr std::uint32_t PadAccept = 0x406415E3u;
inline constexpr std::uint32_t PadBack = 0x911AB364u;
inline constexpr std::uint32_t PadUp = 0x72619778u;
inline constexpr std::uint32_t PadDown = 0x911C0A4Bu;
inline constexpr std::uint32_t PadLeft = 0x9120409Eu;
inline constexpr std::uint32_t PadRight = 0xB5971BF1u;
inline constexpr std::uint32_t PadButton0 = 0xC519BFBFu;
inline constexpr std::uint32_t PadButton4 = 0xC519BFC3u;
inline constexpr std::uint32_t PadButton5 = 0xC519BFC4u;
inline constexpr std::uint32_t ExitComplete = 0xE1FDE1D1u;
} // namespace feng_message

namespace frontend_mode
{
inline constexpr std::uint32_t CarDealer = 0x8000u;
inline constexpr std::uint32_t PoliceDealer = 0x8001u;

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
} // namespace frontend_mode

namespace vehicle_light
{
// VehicleFX::LightID mask used by stock AICopCar code. Native call paths at
// 0x00423448 and 0x00409842 pass the combined 0x7000 mask to IVehicle slots
// 40/41. Keeping the individual bits public also permits per-channel control.
inline constexpr std::uint32_t PoliceRed = 0x1000u;
inline constexpr std::uint32_t PoliceBlue = 0x2000u;
inline constexpr std::uint32_t PoliceCentre = 0x4000u;
inline constexpr std::uint32_t PoliceAll = PoliceRed | PoliceBlue | PoliceCentre;
} // namespace vehicle_light

namespace vehicle_stop
{
// IVehicle::ForceStopType flags. The native offender-busted path passes
// ForceStop. InputPlayer at 0x0068CFE0 consumes InstantStop; AI driving tasks
// need a separate physics override and cannot rely on these flags alone.
inline constexpr std::uint32_t ForceStop = 1u;
inline constexpr std::uint32_t InstantStop = 2u;
inline constexpr std::uint32_t ArrestedFreeRoam = ForceStop | InstantStop;
} // namespace vehicle_stop

namespace sound_control_flag
{
inline constexpr std::uint32_t PauseMenu = 0x02u;
} // namespace sound_control_flag
} // namespace NFSMWSDK::MW05
