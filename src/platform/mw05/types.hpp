#pragma once

// Native identities from NFSPluginSDK Game.MW05, revision
// d238bdffc648498840d17133edb256fa0310d355. Forward declarations let the
// checked views exchange SDK pointers without asking MinGW to generate the
// game's MSVC object layout, virtual destructors or absolute-address calls.
namespace NFSPluginSDK::MW05
{
struct AICopManager;
struct IActivity;
struct IPursuitAI;
struct IRoadBlock;
struct GroundSupportRequest;

namespace Attrib::Gen
{
struct pursuitescalation;
struct pursuitlevels;
struct pursuitsupport;
}

struct AITarget;
struct IPursuit;
struct IVehicle;
struct FECustomizationRecord;
struct IVehicleAI;
struct ISimable;
struct IPerpetrator;
struct GRaceStatus;
struct GRacerInfo;
struct GMilestone;
struct GManager;
struct GRaceBin;
struct RigidBody;
struct IRigidBody;
struct WCollider;
struct FEObject;
struct FECarRecord;
struct IconOption;
struct IconScroller;
struct FrontendScreen;
struct TextureInfo;
struct IRigidVehicle;
struct ISpikeable;
struct VehicleNavigation;
struct RoadNavigation;
struct GRaceParameters;
} // namespace NFSPluginSDK::MW05

namespace cpa
{
namespace native = NFSPluginSDK::MW05;
}
