#pragma once

#include <cstddef>
#include <cstdint>

namespace cpa::career {

inline constexpr std::size_t kHexDigitsPerProfileNameByte = 2u;

inline constexpr std::size_t kMaximumTrackedProfileFiles = 16u;

inline constexpr unsigned kPhoneTextPartCount = 3u;
inline constexpr unsigned kPhoneSenderPart = 1u;
inline constexpr unsigned kPhoneSubjectPart = 2u;
inline constexpr int kPhoneTextCapacity = 1024;
inline constexpr unsigned kSeniorPatrolEntryBin = 12u;
inline constexpr unsigned kPursuitSpecialistEntryBin = 8u;
inline constexpr unsigned kFederalTaskForceEntryBin = 4u;
inline constexpr unsigned kSergeantEntryBin = 1u;
inline constexpr unsigned kLastBlacklistBin = 15u;
inline constexpr std::size_t kGarageDetourCapacity = 16;

inline constexpr std::size_t kLegacySidecarSize = 36u;
inline constexpr std::size_t kCarIsolationSidecarSize = 40u;
inline constexpr std::size_t kCampaignSidecarSize = 148u;
inline constexpr std::size_t kPhoneSidecarSize = 212u;
inline constexpr std::size_t kVehicleSidecarSize = 1816u;
inline constexpr std::size_t kExperienceSidecarSize = 1824u;
inline constexpr int kTemporaryPathReserve = 5;
inline constexpr std::size_t kNativeProfileNameExtent = 16u;
inline constexpr std::uint8_t kStarterFleetNotificationMask = 0x01u;
inline constexpr std::uint8_t kPhoneMessagePending = 0x80u;
inline constexpr std::uint8_t kInvalidPhoneMessageId = 255u;
inline constexpr unsigned kFirstPromotionMessageId = 150u;
inline constexpr std::size_t kPromotionMessageCount = 15;
inline constexpr unsigned kPromotionMessageEnd = kFirstPromotionMessageId + kPromotionMessageCount;
inline constexpr unsigned kPromotionFirstBin = 15u;
inline constexpr std::size_t kVehicleArrestRecordCount = 200;
inline constexpr long long kMinimumNativeProfileSize = 0x44ll;
inline constexpr long long kMaximumNativeProfileSize = 0xFFFFFFFFll;
inline constexpr std::uint32_t kChecksumOffsetBasis = 2166136261u;
inline constexpr std::uint32_t kChecksumPrime = 16777619u;
inline constexpr unsigned long kPhoneDeliveryRetryMs = 1000u;
}  // namespace cpa::career
