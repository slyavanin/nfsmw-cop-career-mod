#include "career/police_profile_codec.hpp"
#include "career/police_profile_archive.hpp"
#include "campaign/police_fleet.hpp"

#include <algorithm>
#include <iterator>

namespace cpa::career
{
namespace
{
using namespace archive;
using SState = CPoliceCareerProfile::SState;
static_assert(PoliceProfileCodec::EncodedSize == sizeof(SModelFleetSidecarFile));
// Versions before v7 did not store XP. Migrate using their historical five
// rank thresholds, not the new configurable service-bin mapping.
std::uint32_t LegacyRankExperience(std::uint8_t bin)
{
    if (bin < 1 || bin > 16)
    {
        return 0;
    }
    if (bin == 1)
    {
        return 500000;
    }
    if (bin <= 4)
    {
        return 250000;
    }
    if (bin <= 8)
    {
        return 100000;
    }
    if (bin <= 12)
    {
        return 25000;
    }
    return 0;
}

template <class Record>
bool MatchesChecksum(Record& record, std::uint32_t expected)
{
    std::array<std::uint8_t, sizeof(Record)> bytes{};
    auto writer = Serializer::Writing(bytes.data(), bytes.size());
    writer.Value("PoliceCareer", record);
    return writer.Complete() && PoliceProfileCodec::Checksum(bytes.data(), bytes.size()) == expected;
}

bool DecodeState(
    const void* data,
    std::size_t size,
    std::uint64_t nativeIdentity,
    std::uint32_t nativeFileSize,
    SState& state,
    const char*& migration
)
{
    SLegacySidecarFile legacyRecord{};
    SCarIsolationSidecarFile isolationRecord{};
    SModelFleetSidecarFile modelFleetRecord{};
    auto& experienceRecord = modelFleetRecord.previous;
    auto& vehicleRecord = experienceRecord.previous;
    auto& phoneRecord = vehicleRecord.previous;
    auto& currentRecord = phoneRecord.previous;
    auto reader = Serializer::Reading(data, size);
    if (size == sizeof(SLegacySidecarFile))
    {
        legacyRecord = {};
        reader.Value("PoliceCareer", legacyRecord);
    }
    else if (size == sizeof(SCarIsolationSidecarFile))
    {
        isolationRecord = {};
        reader.Value("PoliceCareer", isolationRecord);
    }
    else if (size == sizeof(SSidecarFile))
    {
        currentRecord = {};
        reader.Value("PoliceCareer", currentRecord);
    }
    else if (size == sizeof(SPhoneSidecarFile))
    {
        phoneRecord = {};
        reader.Value("PoliceCareer", phoneRecord);
    }
    else if (size == sizeof(SVehicleSidecarFile))
    {
        vehicleRecord = {};
        reader.Value("PoliceCareer", vehicleRecord);
    }
    else if (size == sizeof(SExperienceSidecarFile))
    {
        experienceRecord = {};
        reader.Value("PoliceCareer", experienceRecord);
    }
    else if (size == sizeof(SModelFleetSidecarFile))
    {
        modelFleetRecord = {};
        reader.Value("PoliceCareer", modelFleetRecord);
    }
    if (!reader.Complete())
    {
        return false;
    }

    if (size == sizeof(SLegacySidecarFile))
    {
        auto& legacy = legacyRecord;
        const std::uint32_t nChecksum = legacy.nChecksum;
        legacy.nChecksum = 0u;
        if (legacy.nMagic != kSidecarMagic || legacy.nVersion != kLegacySidecarVersion || legacy.nSize != sizeof(legacy)
            || legacy.nNativeIdentity != nativeIdentity || legacy.nNativeFileSize != nativeFileSize || !MatchesChecksum(
                legacy,
                nChecksum
            ))
        {
            return false;
        }
        state.nCurrentBin = legacy.nCurrentBin;
        state.nClosedCases = legacy.nClosedCases;
        state.nCompletedOperations = legacy.nCompletedOperations;
        state.nServicePoints = legacy.nServicePoints;
        state.nSelectedServiceCar = legacy.nSelectedServiceCar;
        state.nSelectedRacerCar = game::car_record::InvalidKey;
        state.nExperience = std::max(state.nServicePoints, LegacyRankExperience(state.nCurrentBin));
        PoliceCampaignDirector::Normalize(state);
        state.nShownFleetNotificationMask = PoliceFleetProgression::UnlockedVehicleMask(state.ServiceBin());
        state.nPendingFleetNotificationMask = 0u;
        migration = "Police Career loaded a v1 sidecar; campaign migration is pending";
        return true;
    }

    if (size == sizeof(SCarIsolationSidecarFile))
    {
        auto& previous = isolationRecord;
        const std::uint32_t nChecksum = previous.nChecksum;
        previous.nChecksum = 0u;
        if (previous.nMagic != kSidecarMagic || previous.nVersion != kCarIsolationSidecarVersion || previous.nSize !=
            sizeof(previous) || previous.nNativeIdentity != nativeIdentity || previous.nNativeFileSize != nativeFileSize
            || !MatchesChecksum(previous, nChecksum))
        {
            return false;
        }
        state.nCurrentBin = previous.nCurrentBin;
        state.nClosedCases = previous.nClosedCases;
        state.nCompletedOperations = previous.nCompletedOperations;
        state.nServicePoints = previous.nServicePoints;
        state.nSelectedServiceCar = previous.nSelectedServiceCar;
        state.nSelectedRacerCar = previous.nSelectedRacerCar;
        state.nExperience = std::max(state.nServicePoints, LegacyRankExperience(state.nCurrentBin));
        PoliceCampaignDirector::Normalize(state);
        state.nShownFleetNotificationMask = PoliceFleetProgression::UnlockedVehicleMask(state.ServiceBin());
        state.nPendingFleetNotificationMask = 0u;
        migration = "Police Career loaded a v2 sidecar; operation migration is pending";
        return true;
    }

    auto& current = currentRecord;
    const bool modelFleetVersion = current.nVersion == kModelFleetSidecarVersion;
    const bool experienceVersion = current.nVersion == kExperienceSidecarVersion || modelFleetVersion;
    const bool vehicleVersion = current.nVersion == kVehicleSidecarVersion || experienceVersion;
    const bool phoneVersion = current.nVersion == kPhoneSidecarVersion || vehicleVersion;
    const std::uint32_t nChecksum = modelFleetVersion
                                        ? modelFleetRecord.nChecksum
                                        : experienceVersion
                                        ? experienceRecord.nChecksum
                                        : vehicleVersion
                                        ? vehicleRecord.nChecksum
                                        : phoneVersion
                                        ? phoneRecord.nChecksum
                                        : current.nChecksum;
    if (modelFleetVersion)
    {
        modelFleetRecord.nChecksum = 0u;
    }
    if (experienceVersion)
    {
        experienceRecord.nChecksum = 0u;
    }
    current.nChecksum = 0u;
    if (phoneVersion)
    {
        phoneRecord.nChecksum = 0u;
    }
    if (vehicleVersion)
    {
        vehicleRecord.nChecksum = 0u;
    }
    if (current.nMagic != kSidecarMagic || (current.nVersion != kCampaignSidecarVersion && current.nVersion !=
                                            kSidecarVersion && !phoneVersion) || current.nSize != size || size != (
            modelFleetVersion
                ? sizeof(SModelFleetSidecarFile)
                : experienceVersion
                ? sizeof(SExperienceSidecarFile)
                : vehicleVersion
                ? sizeof(SVehicleSidecarFile)
                : phoneVersion
                ? sizeof(SPhoneSidecarFile)
                : sizeof(current)) || current.nNativeIdentity != nativeIdentity || current.nNativeFileSize !=
        nativeFileSize || !(modelFleetVersion
                                ? MatchesChecksum(modelFleetRecord, nChecksum)
                                : experienceVersion
                                ? MatchesChecksum(experienceRecord, nChecksum)
                                : vehicleVersion
                                ? MatchesChecksum(vehicleRecord, nChecksum)
                                : phoneVersion
                                ? MatchesChecksum(phoneRecord, nChecksum)
                                : MatchesChecksum(current, nChecksum)))
    {
        return false;
    }
    state.nCurrentBin = current.nCurrentBin;
    state.nClosedCases = current.nClosedCases;
    state.nCompletedOperations = current.nCompletedOperations;
    state.nServicePoints = current.nServicePoints;
    state.nSelectedServiceCar = current.nSelectedServiceCar;
    state.nSelectedRacerCar = current.nSelectedRacerCar;
    std::copy(
        std::begin(current.nCompletedOperationMasks),
        std::end(current.nCompletedOperationMasks),
        state.nCompletedOperationMasks.begin()
    );
    std::copy(
        std::begin(current.nBestOperationRatings),
        std::end(current.nBestOperationRatings),
        state.nBestOperationRatings.begin()
    );
    state.nCompletedWarrantMask = current.nCompletedWarrantMask;
    state.nTotalArrests = current.nTotalArrests;
    state.nEscapedSuspects = current.nEscapedSuspects;
    state.nProgressGeneration = current.nProgressGeneration;
    state.nCampaignCompleted = current.nCampaignCompleted;
    if (phoneVersion)
    {
        for (std::size_t i = 0; i < state.promotionMessages.size(); ++i)
        {
            const auto& message = phoneRecord.messages[i];
            if (message.id != kInvalidPhoneMessageId && message.id != kFirstPromotionMessageId + i)
            {
                return false;
            }
            state.promotionMessages[i] = message;
        }
    }
    if (vehicleVersion)
    {
        for (std::size_t i = 0; i < state.vehicleArrests.size(); ++i)
        {
            const auto& entry = vehicleRecord.vehicles[i];
            if (entry.key == game::car_record::InvalidKey && entry.count != 0u)
            {
                return false;
            }
            for (std::size_t j = 0; j < i; ++j)
            {
                if (entry.key != game::car_record::InvalidKey && state.vehicleArrests[j].key == entry.key)
                {
                    return false;
                }
            }
            state.vehicleArrests[i] = entry;
        }
    }
    state.nExperience = experienceVersion
                            ? experienceRecord.nExperience
                            : std::max(state.nServicePoints, LegacyRankExperience(state.nCurrentBin));
    PoliceCampaignDirector::Normalize(state);
    if (current.nVersion == kCampaignSidecarVersion)
    {
        state.nShownFleetNotificationMask = PoliceFleetProgression::UnlockedVehicleMask(state.ServiceBin());
        state.nPendingFleetNotificationMask = 0u;
        migration = "Police Career loaded a v3 sidecar; fleet notification migration is pending";
    }
    else
    {
        const std::uint16_t nKnownFleet = PoliceFleetProgression::UnlockedVehicleMask(state.ServiceBin());
        state.nShownFleetNotificationMask = static_cast<std::uint16_t>((modelFleetVersion
                                                                            ? modelFleetRecord.
                                                                            nShownFleetNotificationMask
                                                                            : current.nShownFleetNotificationMask) &
                                                                       nKnownFleet);
        state.nShownFleetNotificationMask |= kStarterFleetNotificationMask;
        state.nPendingFleetNotificationMask = static_cast<std::uint16_t>((modelFleetVersion
                                                                              ? modelFleetRecord.
                                                                              nPendingFleetNotificationMask
                                                                              : current.nPendingFleetNotificationMask) &
                                                                         nKnownFleet & ~state.
                                                                         nShownFleetNotificationMask);
    }
    if (!phoneVersion)
    {
        // Keep notifications which were pending in a v4 save, without
        // replaying promotions already acknowledged by the old garage dialog.
        for (std::size_t i = 1u; i < PoliceFleetProgression::Vehicles().size(); ++i)
        {
            if (!(state.nPendingFleetNotificationMask & (1u << i)))
            {
                continue;
            }
            const auto unlockBin = PoliceFleetProgression::Vehicles()[i].unlockAtBin;
            if (unlockBin > kPromotionFirstBin)
            {
                continue;
            }
            const auto index = kPromotionFirstBin - unlockBin;
            state.promotionMessages[index] = {
                static_cast<std::uint8_t>(kFirstPromotionMessageId + index),
                nfs::PhoneMessage::Pending,
                0u
            };
        }
    }
    return true;
}
} // namespace

bool PoliceProfileCodec::IsSupportedSize(std::size_t size)
{
    return size == sizeof(SLegacySidecarFile) || size == sizeof(SCarIsolationSidecarFile) || size == sizeof(
               SSidecarFile) || size == sizeof(SPhoneSidecarFile) || size == sizeof(SVehicleSidecarFile) || size ==
           sizeof(SExperienceSidecarFile) || size == sizeof(SModelFleetSidecarFile);
}

bool PoliceProfileCodec::Decode(
    const void* data,
    std::size_t size,
    std::uint64_t nativeIdentity,
    std::uint32_t nativeFileSize,
    SState& state,
    const char*& migration
)
{
    migration = nullptr;
    if (!data || !IsSupportedSize(size))
    {
        return false;
    }
    auto candidate = state;
    const char* candidateMigration = nullptr;
    if (!DecodeState(data, size, nativeIdentity, nativeFileSize, candidate, candidateMigration))
    {
        return false;
    }
    state = candidate;
    migration = candidateMigration;
    return true;
}

bool PoliceProfileCodec::Encode(
    std::uint64_t nativeIdentity,
    std::uint32_t nativeFileSize,
    const SState& state,
    Buffer& output
)
{
    SModelFleetSidecarFile modelFleet{};
    auto& experience = modelFleet.previous;
    auto& vehicles = experience.previous;
    auto& phone = vehicles.previous;
    auto& file = phone.previous;
    file.nVersion = kModelFleetSidecarVersion;
    file.nSize = static_cast<std::uint16_t>(sizeof(modelFleet));
    file.nNativeIdentity = nativeIdentity;
    file.nNativeFileSize = nativeFileSize;
    file.nCurrentBin = state.nCurrentBin;
    file.nClosedCases = state.nClosedCases;
    file.nCompletedOperations = state.nCompletedOperations;
    file.nServicePoints = state.nServicePoints;
    file.nSelectedServiceCar = state.nSelectedServiceCar;
    file.nSelectedRacerCar = state.nSelectedRacerCar;
    std::copy(
        state.nCompletedOperationMasks.begin(),
        state.nCompletedOperationMasks.end(),
        std::begin(file.nCompletedOperationMasks)
    );
    std::copy(
        state.nBestOperationRatings.begin(),
        state.nBestOperationRatings.end(),
        std::begin(file.nBestOperationRatings)
    );
    file.nCompletedWarrantMask = state.nCompletedWarrantMask;
    file.nTotalArrests = state.nTotalArrests;
    file.nEscapedSuspects = state.nEscapedSuspects;
    file.nProgressGeneration = state.nProgressGeneration;
    file.nCampaignCompleted = state.nCampaignCompleted;
    file.nPendingFleetNotificationMask = static_cast<std::uint8_t>(state.nPendingFleetNotificationMask);
    modelFleet.nPendingFleetNotificationMask = state.nPendingFleetNotificationMask;
    file.nShownFleetNotificationMask = static_cast<std::uint8_t>(state.nShownFleetNotificationMask);
    modelFleet.nShownFleetNotificationMask = state.nShownFleetNotificationMask;
    file.nChecksum = 0u;
    std::copy(state.promotionMessages.begin(), state.promotionMessages.end(), std::begin(phone.messages));
    std::copy(state.vehicleArrests.begin(), state.vehicleArrests.end(), std::begin(vehicles.vehicles));
    experience.nExperience = state.nExperience;

    Buffer encoded{};
    auto writer = Serializer::Writing(encoded.data(), encoded.size());
    writer.Value("PoliceCareer", modelFleet);
    if (!writer.Complete())
    {
        return false;
    }

    modelFleet.nChecksum = Checksum(encoded.data(), encoded.size());
    auto finalWriter = Serializer::Writing(encoded.data(), encoded.size());
    finalWriter.Value("PoliceCareer", modelFleet);
    if (!finalWriter.Complete())
    {
        return false;
    }
    output = encoded;
    return true;
}

std::uint32_t PoliceProfileCodec::Checksum(const void* pData, std::size_t nSize)
{
    const auto* pBytes = static_cast<const std::uint8_t*>(pData);
    std::uint32_t nHash = kChecksumOffsetBasis;
    for (std::size_t i = 0u; i < nSize; ++i)
    {
        nHash ^= pBytes[i];
        nHash *= kChecksumPrime;
    }
    return nHash;
}
} // namespace cpa::career
