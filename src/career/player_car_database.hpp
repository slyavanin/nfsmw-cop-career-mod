#pragma once

#include "platform/mw05/types.hpp"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace cpa::nfs
{
class CarAppearanceView;

struct CarRecordSnapshot final
{
    std::uint32_t key = 0xFFFFFFFFu;
    std::uint32_t frontendKey = 0;
    std::uint32_t vehicleKey = 0;
    std::uint32_t filterBits = 0;
    std::uint8_t customizationHandle = 0xFF;
    std::uint8_t careerHandle = 0xFF;
};

enum class CarRecordFilter
{
    All, Career, VisibleCareer
};

enum class CareerCarCreateStatus
{
    Created,
    Unavailable,
    Unsupported,
    InvalidSource,
    NoCarSlots,
    NoCustomizationSlots,
    NoCareerSlots,
    NativeFailure
};

struct CareerCarCreateResult final
{
    CareerCarCreateStatus status = CareerCarCreateStatus::Unavailable;
    CarRecordSnapshot car{};
};

// Borrowed FECarRecord. Callers obtain records from a validated database;
// individual accessors preserve the native record's identity and category bits.
class CarRecordView final
{
public:
    explicit CarRecordView(const native::FECarRecord* record) :
        m_record(record)
    {
    }

    explicit CarRecordView(native::FECarRecord* record) :
        m_record(record),
        m_writable(record)
    {
    }

    std::uint32_t GetKey() const;
    bool CanReadKey() const;
    bool MatchesModel(std::uint32_t ecar, std::uint32_t pvehicle) const;
    bool HasCareerVisibility() const;
    bool IsCareerVehicle() const;
    bool SetCareerVisibility(bool visible) const;

private:
    const native::FECarRecord* m_record;
    native::FECarRecord* m_writable = nullptr;
};

// Borrowed database within the current UserProfile. The caller resolves the
// complete database extent before constructing this view; no pointer ownership.
class PlayerCarDatabaseView final
{
public:
    explicit PlayerCarDatabaseView(native::PlayerCarDatabase* database);

    native::PlayerCarDatabase* GetNativeObject() const
    {
        return database;
    }

    static std::size_t GetCapacity();
    static bool CanCreateCareerCar();
    bool IsValid() const;
    bool ReadCar(std::uint32_t key, CarRecordSnapshot& car) const;
    bool EnumerateCars(std::vector<CarRecordSnapshot>& cars, CarRecordFilter filter = CarRecordFilter::All) const;
    // Synchronous frontend operation; does not select the car or save the profile.
    CareerCarCreateResult TryCreateCareerCar(std::uint32_t sourceKey) const;
    bool SetCareerVisibility(std::uint32_t key, bool visible) const;
    bool ReadInstalledPart(std::uint32_t key, std::size_t slot, std::int16_t& partIndex) const;
    // Prepared appearance for the same model; no live render/physics rebuild or save.
    bool ApplyAppearanceParts(std::uint32_t key, const CarAppearanceView& appearance) const;
    // Initialize a stock source record off-list, then publish into a free slot.
    // Existing keys must match both identities. No career ownership is added.
    bool EnsureSourceRecord(std::uint32_t identityA, std::uint32_t identityB, std::uint32_t sourceKey) const;
    // Requires CanCreateCareerCar before the mutation transaction begins.
    native::FECarRecord* CreateCareerCar(std::uint32_t sourceKey) const;
    native::FECarRecord* GetCarRecord(std::size_t index) const;
    bool IsCarRecordUsed(std::size_t index) const;
    bool IsCareerVehicleRecord(const native::FECarRecord* record) const;
    bool IsCareerVehicleVisible(const native::FECarRecord* record) const;
    native::FECarRecord* FindCarRecordByKey(std::uint32_t key) const;
    bool HasSource(std::uint32_t sourceKey) const;
    native::FECarRecord* FindCareerVehicle(
        std::uint32_t identityA,
        std::uint32_t identityB,
        std::uint32_t sourceKey
    ) const;
    void SetCareerVehicleVisible(native::FECarRecord* record, bool visible) const;
    std::uint32_t GetFirstVisibleCareerVehicleKey(native::FECarRecord* const* excluded, std::size_t excludedCount) const;
    std::size_t GetFreeCarRecordCount() const;
    std::size_t GetFreeCustomizationRecordCount() const;
    std::size_t GetFreeCareerRecordCount() const;

private:
    native::FECustomizationRecord* FindCustomization(std::uint32_t key) const;
    native::PlayerCarDatabase* database = nullptr;
};

// Local pair of borrowed native objects, resolved for one frontend operation.
// This is not a reconstructed native aggregate layout.
struct CareerCarContext final
{
    static CareerCarContext Resolve();
    static bool CanCaptureCarStable();
    // Requires a resolved context and CanCaptureCarStable before mutation.
    void CaptureCarStable() const;
    bool SelectCurrentCar(std::uint32_t carKey) const;

    native::FrontendDatabase* frontendDatabase = nullptr;
    native::UserProfile* userProfile = nullptr;
};
} // namespace cpa::nfs
