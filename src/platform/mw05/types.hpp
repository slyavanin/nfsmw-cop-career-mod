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
} // namespace Attrib::Gen

struct AITarget;
struct IPursuit;
struct IVehicle;
struct IAIHelicopter;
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
struct FEText;
struct ResourceFile;
struct MusicFlow;
struct MusicContext;
struct CameraCollision;
struct CameraVector;
struct FEPackage;
struct FEngManager;
struct FECarRecord;
struct CarPart;
struct IconScrollerController;
struct SmsContext;
struct FECareerRecord;
struct HudHeatMeter;
struct CollisionEvent;
struct TireDamageEvent;
struct TireBlowoutMessage;
struct GridMenu;
struct GridMenuOption;
struct HudGenericMessage;
struct HudPursuitBoard;
struct HudBustedMeter;
struct HudGetAwayMeter;
struct HudWidgetArray;
struct HudMinimap;
struct SetupFlow;
struct StrategyFlow;
struct RoadblockFlow;
struct SimActivityImplementation;
struct SimActivityNode;
struct SoundAI;
struct EAXCop;
struct SpeechDispatcher;
struct SpeechEvent;
struct SpeechQueue;
struct VoiceRegistry;
struct InterfaceHandle;
struct Ride;
struct AttributeCollection;
struct AttributeInstance;
struct UIMilestones;
struct BountyOption;
struct BountyScreen;
struct ReputationOverview;
struct MapInterpolator;
struct FrontendMap;
struct FrontendMapResource;
struct SimInterface;
struct SimAttachable;
struct SimObject;
struct SelectablePart;
struct CarCustomizeManager;
struct PlayerCarDatabase;
struct FrontendDatabase;
struct UserProfile;
struct CareerRaceRecord;
struct CareerRaceDatabase;
struct FEngScreenMetadata;
struct FrontendOwner;
struct FrontendScreenContext;
struct FEngResourceChunk;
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
