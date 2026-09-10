#pragma once

// Native identities from NFSPluginSDK Game.MW05, revision
// d238bdffc648498840d17133edb256fa0310d355. Forward declarations let the
// checked views exchange SDK pointers without asking MinGW to generate the
// game's MSVC object layout, virtual destructors or absolute-address calls.
namespace NFSPluginSDK::MW05 {
struct AITarget;
struct IPursuit;
struct IVehicle;
struct IVehicleAI;
struct ISimable;
struct IPerpetrator;
struct GRaceStatus;
}  // namespace NFSPluginSDK::MW05
