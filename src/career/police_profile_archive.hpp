#pragma once
#include "platform/sdk.hpp"

#include "career/police_career_profile.hpp"
#include "core/serializer.hpp"

namespace cpa::career::archive
{
// Historical packed schemas retained for migration/checksum compatibility.
// The archive writes fields explicitly; it never writes object padding.
constexpr std::uint32_t kSidecarMagic = 0x43504150u; // "PAPC"
constexpr std::uint16_t kLegacySidecarVersion = 1u;
constexpr std::uint16_t kCarIsolationSidecarVersion = 2u;
constexpr std::uint16_t kCampaignSidecarVersion = 3u;
constexpr std::uint16_t kSidecarVersion = 4u;
constexpr std::uint16_t kPhoneSidecarVersion = 5u;
constexpr std::uint16_t kVehicleSidecarVersion = 6u;
constexpr std::uint16_t kExperienceSidecarVersion = 7u;
constexpr std::uint16_t kModelFleetSidecarVersion = 8u;
constexpr std::uint16_t kMilestoneSidecarVersion = 9u;
constexpr std::uint16_t kCaseExperienceSidecarVersion = 10u;
constexpr std::uint16_t kQuickArrestsSidecarVersion = 11u;
constexpr std::uint16_t kFleetRegistrySidecarVersion = 12u;

#pragma pack(push, 1)
struct SLegacySidecarFile final
{
    std::uint32_t nMagic = kSidecarMagic;
    std::uint16_t nVersion = kLegacySidecarVersion;
    std::uint16_t nSize = 0u;
    std::uint64_t nNativeIdentity = 0u;
    std::uint32_t nNativeFileSize = 0u;
    std::uint8_t nCurrentBin = PoliceCampaignFirstBin;
    std::uint8_t nClosedCases = 0u;
    std::uint16_t nCompletedOperations = 0u;
    std::uint32_t nServicePoints = 0u;
    std::uint32_t nSelectedServiceCar = mw05::car_record::InvalidKey;
    std::uint32_t nChecksum = 0u;

    void Serialize(Serializer& ser)
    {
        ser.Value("nMagic", nMagic);
        ser.Value("nVersion", nVersion);
        ser.Value("nSize", nSize);
        ser.Value("nNativeIdentity", nNativeIdentity);
        ser.Value("nNativeFileSize", nNativeFileSize);
        ser.Value("nCurrentBin", nCurrentBin);
        ser.Value("nClosedCases", nClosedCases);
        ser.Value("nCompletedOperations", nCompletedOperations);
        ser.Value("nServicePoints", nServicePoints);
        ser.Value("nSelectedServiceCar", nSelectedServiceCar);
        ser.Value("nChecksum", nChecksum);
    }
};

struct SCarIsolationSidecarFile final
{
    std::uint32_t nMagic = kSidecarMagic;
    std::uint16_t nVersion = kCarIsolationSidecarVersion;
    std::uint16_t nSize = 0u;
    std::uint64_t nNativeIdentity = 0u;
    std::uint32_t nNativeFileSize = 0u;
    std::uint8_t nCurrentBin = PoliceCampaignFirstBin;
    std::uint8_t nClosedCases = 0u;
    std::uint16_t nCompletedOperations = 0u;
    std::uint32_t nServicePoints = 0u;
    std::uint32_t nSelectedServiceCar = mw05::car_record::InvalidKey;
    std::uint32_t nSelectedRacerCar = mw05::car_record::InvalidKey;
    std::uint32_t nChecksum = 0u;

    void Serialize(Serializer& ser)
    {
        ser.Value("nMagic", nMagic);
        ser.Value("nVersion", nVersion);
        ser.Value("nSize", nSize);
        ser.Value("nNativeIdentity", nNativeIdentity);
        ser.Value("nNativeFileSize", nNativeFileSize);
        ser.Value("nCurrentBin", nCurrentBin);
        ser.Value("nClosedCases", nClosedCases);
        ser.Value("nCompletedOperations", nCompletedOperations);
        ser.Value("nServicePoints", nServicePoints);
        ser.Value("nSelectedServiceCar", nSelectedServiceCar);
        ser.Value("nSelectedRacerCar", nSelectedRacerCar);
        ser.Value("nChecksum", nChecksum);
    }
};

struct SSidecarFile final
{
    std::uint32_t nMagic = kSidecarMagic;
    std::uint16_t nVersion = kSidecarVersion;
    std::uint16_t nSize = 0u;
    std::uint64_t nNativeIdentity = 0u;
    std::uint32_t nNativeFileSize = 0u;
    std::uint8_t nCurrentBin = PoliceCampaignFirstBin;
    std::uint8_t nClosedCases = 0u;
    std::uint16_t nCompletedOperations = 0u;
    std::uint32_t nServicePoints = 0u;
    std::uint32_t nSelectedServiceCar = mw05::car_record::InvalidKey;
    std::uint32_t nSelectedRacerCar = mw05::car_record::InvalidKey;
    std::uint8_t nCompletedOperationMasks[PoliceCampaignCaseCount]{};
    std::uint8_t nBestOperationRatings[PoliceCampaignCaseCount * PoliceCampaignMaximumOperationsPerCase]{};
    std::uint16_t nCompletedWarrantMask = 0u;
    std::uint32_t nTotalArrests = 0u;
    std::uint32_t nEscapedSuspects = 0u;
    std::uint32_t nProgressGeneration = 0u;
    std::uint8_t nCampaignCompleted = 0u;
    std::uint8_t nPendingFleetNotificationMask = 0u;
    std::uint8_t nShownFleetNotificationMask = kStarterFleetNotificationMask;
    std::uint8_t nReserved = 0u;
    std::uint32_t nChecksum = 0u;

    void Serialize(Serializer& ser)
    {
        ser.Value("nMagic", nMagic);
        ser.Value("nVersion", nVersion);
        ser.Value("nSize", nSize);
        ser.Value("nNativeIdentity", nNativeIdentity);
        ser.Value("nNativeFileSize", nNativeFileSize);
        ser.Value("nCurrentBin", nCurrentBin);
        ser.Value("nClosedCases", nClosedCases);
        ser.Value("nCompletedOperations", nCompletedOperations);
        ser.Value("nServicePoints", nServicePoints);
        ser.Value("nSelectedServiceCar", nSelectedServiceCar);
        ser.Value("nSelectedRacerCar", nSelectedRacerCar);
        ser.Value("nCompletedOperationMasks", nCompletedOperationMasks);
        ser.Value("nBestOperationRatings", nBestOperationRatings);
        ser.Value("nCompletedWarrantMask", nCompletedWarrantMask);
        ser.Value("nTotalArrests", nTotalArrests);
        ser.Value("nEscapedSuspects", nEscapedSuspects);
        ser.Value("nProgressGeneration", nProgressGeneration);
        ser.Value("nCampaignCompleted", nCampaignCompleted);
        ser.Value("nPendingFleetNotificationMask", nPendingFleetNotificationMask);
        ser.Value("nShownFleetNotificationMask", nShownFleetNotificationMask);
        ser.Value("nReserved", nReserved);
        ser.Value("nChecksum", nChecksum);
    }
};

struct SPhoneSidecarFile final
{
    SSidecarFile previous{};
    CPoliceCareerProfile::SPhoneMessage messages[kPromotionMessageCount]{};
    std::uint32_t nChecksum = 0u;

    void Serialize(Serializer& ser)
    {
        ser.Value("previous", previous);
        ser.Value("messages", messages);
        ser.Value("nChecksum", nChecksum);
    }
};

struct SVehicleSidecarFile final
{
    SPhoneSidecarFile previous{};
    CPoliceCareerProfile::SVehicleArrests vehicles[kVehicleArrestRecordCount]{};
    std::uint32_t nChecksum = 0u;

    void Serialize(Serializer& ser)
    {
        ser.Value("previous", previous);
        ser.Value("vehicles", vehicles);
        ser.Value("nChecksum", nChecksum);
    }
};

struct SExperienceSidecarFile final
{
    SVehicleSidecarFile previous{};
    std::uint32_t nExperience = 0u;
    std::uint32_t nChecksum = 0u;

    void Serialize(Serializer& ser)
    {
        ser.Value("previous", previous);
        ser.Value("nExperience", nExperience);
        ser.Value("nChecksum", nChecksum);
    }
};

struct SModelFleetSidecarFile final
{
    SExperienceSidecarFile previous{};
    std::uint16_t nPendingFleetNotificationMask = 0u;
    std::uint16_t nShownFleetNotificationMask = kStarterFleetNotificationMask;
    std::uint32_t nChecksum = 0u;

    void Serialize(Serializer& ser)
    {
        ser.Value("previous", previous);
        ser.Value("nPendingFleetNotificationMask", nPendingFleetNotificationMask);
        ser.Value("nShownFleetNotificationMask", nShownFleetNotificationMask);
        ser.Value("nChecksum", nChecksum);
    }
};

struct SMilestoneSidecarFile final
{
    SModelFleetSidecarFile previous{};
    std::uint8_t masks[PoliceCampaignCaseCount]{};
    std::uint16_t arrests[PoliceCampaignCaseCount]{};
    std::uint8_t tracked = 0xFFu;
    std::uint32_t nChecksum = 0u;

    void Serialize(Serializer& ser)
    {
        ser.Value("previous", previous);
        ser.Value("masks", masks);
        ser.Value("arrests", arrests);
        ser.Value("tracked", tracked);
        ser.Value("nChecksum", nChecksum);
    }
};

struct SCaseExperienceSidecarFile final
{
    SMilestoneSidecarFile previous{};
    std::uint32_t experience[PoliceCampaignCaseCount]{};
    std::uint32_t nChecksum = 0u;

    void Serialize(Serializer& ser)
    {
        ser.Value("previous", previous);
        ser.Value("experience", experience);
        ser.Value("nChecksum", nChecksum);
    }
};

struct SQuickArrestsSidecarFile final
{
    SCaseExperienceSidecarFile previous{};
    std::uint16_t arrests[PoliceCampaignCaseCount]{};
    std::uint32_t nChecksum = 0u;

    void Serialize(Serializer& ser)
    {
        ser.Value("previous", previous);
        ser.Value("arrests", arrests);
        ser.Value("nChecksum", nChecksum);
    }
};

struct SFleetRegistrySidecarFile final
{
    SQuickArrestsSidecarFile previous{};
    CPoliceCareerProfile::SKnownFleetModel models[CPoliceCareerProfile::kKnownFleetModelCount]{};
    std::uint32_t nChecksum = 0;

    void Serialize(Serializer& ser)
    {
        ser.Value("previous", previous);
        ser.Value("models", models);
        ser.Value("nChecksum", nChecksum);
    }
};
#pragma pack(pop)

static_assert(
    sizeof(SLegacySidecarFile) == kLegacySidecarSize && sizeof(SCarIsolationSidecarFile) == kCarIsolationSidecarSize &&
    sizeof(SSidecarFile) == kCampaignSidecarSize && sizeof(SPhoneSidecarFile) == kPhoneSidecarSize && sizeof(
        SVehicleSidecarFile) == kVehicleSidecarSize && sizeof(SExperienceSidecarFile) == kExperienceSidecarSize &&
    sizeof(SModelFleetSidecarFile) == 1832u && sizeof(SMilestoneSidecarFile) == 1882u,
    "Police sidecar ABI changed without matching migration logic"
);
} // namespace cpa::career::archive
