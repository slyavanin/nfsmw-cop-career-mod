#include "platform/sdk.hpp"
#include "career/police_profile_codec.hpp"
#include "career/police_profile_archive.hpp"
#include "career/police_fleet.hpp"

#include <algorithm>
#include <iterator>

namespace cpa::career
{
namespace
{
using namespace archive;
using SState = CPoliceCareerProfile::SState;
static_assert(PoliceProfileCodec::EncodedSize == sizeof(SFleetRegistrySidecarFile));
// Versions before v7 did not store XP. Migrate using their historical five
// rank thresholds, not the new configurable service-bin mapping.
std::uint32_t GetLegacyRankExperience(std::uint8_t bin)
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
    auto writer = Serializer::CreateWriter(bytes.data(), bytes.size());
    writer.Value("PoliceCareer", record);
    return writer.IsComplete() && PoliceProfileCodec::CalculateChecksum(bytes.data(), bytes.size()) == expected;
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
    SFleetRegistrySidecarFile registryRecord{};
    auto& quickRecord = registryRecord.previous;
    auto& caseRecord = quickRecord.previous;
    auto& milestoneRecord = caseRecord.previous;
    auto& modelFleetRecord = milestoneRecord.previous;
    auto& experienceRecord = modelFleetRecord.previous;
    auto& vehicleRecord = experienceRecord.previous;
    auto& phoneRecord = vehicleRecord.previous;
    auto& currentRecord = phoneRecord.previous;
    auto reader = Serializer::CreateReader(data, size);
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
        vehicleRecord = SVehicleSidecarFile{};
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
    else if (size == sizeof(SMilestoneSidecarFile))
    {
        reader.Value("PoliceCareer", milestoneRecord);
    }
    else if (size == sizeof(SCaseExperienceSidecarFile))
    {
        reader.Value("PoliceCareer", caseRecord);
    }
    else if (size == sizeof(SQuickArrestsSidecarFile))
    {
        reader.Value("PoliceCareer", quickRecord);
    }
    else if (size == sizeof(SFleetRegistrySidecarFile))
    {
        reader.Value("PoliceCareer", registryRecord);
    }
    if (!reader.IsComplete())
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
        state.nSelectedRacerCar = mw05::car_record::InvalidKey;
        state.nExperience = std::max(state.nServicePoints, GetLegacyRankExperience(state.nCurrentBin));
        PoliceCampaignDirector::Normalize(state);
        state.nShownFleetNotificationMask = PoliceFleetProgression::GetUnlockedVehicleMask(state.GetServiceBin());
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
        state.nExperience = std::max(state.nServicePoints, GetLegacyRankExperience(state.nCurrentBin));
        PoliceCampaignDirector::Normalize(state);
        state.nShownFleetNotificationMask = PoliceFleetProgression::GetUnlockedVehicleMask(state.GetServiceBin());
        state.nPendingFleetNotificationMask = 0u;
        migration = "Police Career loaded a v2 sidecar; operation migration is pending";
        return true;
    }

    auto& current = currentRecord;
    const bool registryVersion = current.nVersion == kFleetRegistrySidecarVersion;
    const bool quickVersion = current.nVersion == kQuickArrestsSidecarVersion || registryVersion;
    const bool caseVersion = current.nVersion == kCaseExperienceSidecarVersion || quickVersion;
    const bool milestoneVersion = current.nVersion == kMilestoneSidecarVersion || caseVersion;
    const bool modelFleetVersion = current.nVersion == kModelFleetSidecarVersion || milestoneVersion;
    const bool experienceVersion = current.nVersion == kExperienceSidecarVersion || modelFleetVersion;
    const bool vehicleVersion = current.nVersion == kVehicleSidecarVersion || experienceVersion;
    const bool phoneVersion = current.nVersion == kPhoneSidecarVersion || vehicleVersion;
    const std::uint32_t nChecksum = registryVersion
                                        ? registryRecord.nChecksum
                                        : quickVersion
                                        ? quickRecord.nChecksum
                                        : caseVersion
                                        ? caseRecord.nChecksum
                                        : milestoneVersion
                                        ? milestoneRecord.nChecksum
                                        : modelFleetVersion
                                        ? modelFleetRecord.nChecksum
                                        : experienceVersion
                                        ? experienceRecord.nChecksum
                                        : vehicleVersion
                                        ? vehicleRecord.nChecksum
                                        : phoneVersion
                                        ? phoneRecord.nChecksum
                                        : current.nChecksum;
    if (registryVersion)
        registryRecord.nChecksum = 0;
    if (quickVersion)
    {
        quickRecord.nChecksum = 0u;
    }
    if (caseVersion)
    {
        caseRecord.nChecksum = 0u;
    }
    if (milestoneVersion)
    {
        milestoneRecord.nChecksum = 0u;
    }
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
            registryVersion
                ? sizeof(SFleetRegistrySidecarFile)
                : quickVersion
                ? sizeof(SQuickArrestsSidecarFile)
                : caseVersion
                ? sizeof(SCaseExperienceSidecarFile)
                : milestoneVersion
                ? sizeof(SMilestoneSidecarFile)
                : modelFleetVersion
                ? sizeof(SModelFleetSidecarFile)
                : experienceVersion
                ? sizeof(SExperienceSidecarFile)
                : vehicleVersion
                ? sizeof(SVehicleSidecarFile)
                : phoneVersion
                ? sizeof(SPhoneSidecarFile)
                : sizeof(current)) || current.nNativeIdentity != nativeIdentity || current.nNativeFileSize !=
        nativeFileSize || !(registryVersion
                                ? MatchesChecksum(registryRecord, nChecksum)
                                : quickVersion
                                ? MatchesChecksum(quickRecord, nChecksum)
                                : caseVersion
                                ? MatchesChecksum(caseRecord, nChecksum)
                                : milestoneVersion
                                ? MatchesChecksum(milestoneRecord, nChecksum)
                                : modelFleetVersion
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
    if (registryVersion)
    {
        for (std::size_t i = 0; i < state.knownFleetModels.size(); ++i)
        {
            const auto& entry = registryRecord.models[i];
            if ((!entry.key && entry.slot) || entry.slot >= kPoliceFleetVehicleCount)
                return false;
            for (std::size_t j = 0; entry.key && j < i; ++j)
                if (registryRecord.models[j].key == entry.key)
                    return false;
            state.knownFleetModels[i] = entry;
        }
    }
    else
        migration = "Police Career fleet registry migration is pending";
    if (quickVersion)
    {
        std::copy(std::begin(quickRecord.arrests), std::end(quickRecord.arrests), state.nQuickMilestoneArrests.begin());
    }
    if (caseVersion)
    {
        std::copy(std::begin(caseRecord.experience), std::end(caseRecord.experience), state.nCaseExperience.begin());
    }
    if (milestoneVersion)
    {
        std::copy(std::begin(milestoneRecord.masks), std::end(milestoneRecord.masks), state.nMilestoneMasks.begin());
        std::copy(
            std::begin(milestoneRecord.arrests),
            std::end(milestoneRecord.arrests),
            state.nMilestoneArrests.begin()
        );
        state.nTrackedMilestone = milestoneRecord.tracked;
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
            if (entry.key == mw05::car_record::InvalidKey && entry.count != 0u)
            {
                return false;
            }
            for (std::size_t j = 0; j < i; ++j)
            {
                if (entry.key != mw05::car_record::InvalidKey && state.vehicleArrests[j].key == entry.key)
                {
                    return false;
                }
            }
            state.vehicleArrests[i] = entry;
        }
    }
    state.nExperience = experienceVersion
                            ? experienceRecord.nExperience
                            : std::max(state.nServicePoints, GetLegacyRankExperience(state.nCurrentBin));
    PoliceCampaignDirector::Normalize(state);
    if (current.nVersion == kCampaignSidecarVersion)
    {
        state.nShownFleetNotificationMask = PoliceFleetProgression::GetUnlockedVehicleMask(state.GetServiceBin());
        state.nPendingFleetNotificationMask = 0u;
        migration = "Police Career loaded a v3 sidecar; fleet notification migration is pending";
    }
    else
    {
        const std::uint16_t nKnownFleet = PoliceFleetProgression::GetUnlockedVehicleMask(state.GetServiceBin());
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
        for (std::size_t i = 1u; i < PoliceFleetProgression::GetVehicles().size(); ++i)
        {
            if (!(state.nPendingFleetNotificationMask & (1u << i)))
            {
                continue;
            }
            const auto unlockBin = PoliceFleetProgression::GetVehicles()[i].unlockAtBin;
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
           sizeof(SExperienceSidecarFile) || size == sizeof(SModelFleetSidecarFile) || size == sizeof(
               SMilestoneSidecarFile) || size == sizeof(SCaseExperienceSidecarFile) || size == sizeof(
               SQuickArrestsSidecarFile) || size == sizeof(SFleetRegistrySidecarFile);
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
    SState candidate{};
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
    SFleetRegistrySidecarFile registryRecord{};
    auto& quickRecord = registryRecord.previous;
    auto& caseRecord = quickRecord.previous;
    auto& milestone = caseRecord.previous;
    auto& modelFleet = milestone.previous;
    auto& experience = modelFleet.previous;
    auto& vehicles = experience.previous;
    auto& phone = vehicles.previous;
    auto& file = phone.previous;
    file.nVersion = kFleetRegistrySidecarVersion;
    file.nSize = static_cast<std::uint16_t>(sizeof(registryRecord));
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

    std::copy(state.nMilestoneMasks.begin(), state.nMilestoneMasks.end(), std::begin(milestone.masks));
    std::copy(state.nMilestoneArrests.begin(), state.nMilestoneArrests.end(), std::begin(milestone.arrests));
    milestone.tracked = state.nTrackedMilestone;

    std::copy(state.nCaseExperience.begin(), state.nCaseExperience.end(), std::begin(caseRecord.experience));
    std::copy(
        state.nQuickMilestoneArrests.begin(),
        state.nQuickMilestoneArrests.end(),
        std::begin(quickRecord.arrests)
    );
    std::copy(state.knownFleetModels.begin(), state.knownFleetModels.end(), std::begin(registryRecord.models));
    Buffer encoded{};
    auto writer = Serializer::CreateWriter(encoded.data(), encoded.size());
    writer.Value("PoliceCareer", registryRecord);
    if (!writer.IsComplete())
    {
        return false;
    }

    registryRecord.nChecksum = CalculateChecksum(encoded.data(), encoded.size());
    auto finalWriter = Serializer::CreateWriter(encoded.data(), encoded.size());
    finalWriter.Value("PoliceCareer", registryRecord);
    if (!finalWriter.IsComplete())
    {
        return false;
    }
    output = encoded;
    return true;
}

std::uint32_t PoliceProfileCodec::CalculateChecksum(const void* pData, std::size_t nSize)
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
