#pragma once

#include "platform/mw05/types.hpp"
#include <cstddef>
#include <cstdint>

namespace cpa::nfs
{
// Borrowed FECarRecord. Callers obtain records from a validated database;
// individual accessors preserve the native record's identity and category bits.
class CarRecordView final
{
public:
    explicit CarRecordView(
    const native::FECarRecord* record) :
        m_record(record)
    {
    }
    explicit CarRecordView(
    native::FECarRecord* record) :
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
    static std::size_t Capacity();
    static bool CanCreateCareerCar();
    // Initialize a stock source record off-list, then publish into a free slot.
    // Existing keys must match both identities. No career ownership is added.
    bool EnsureSourceRecord(std::uint32_t identityA, std::uint32_t identityB, std::uint32_t sourceKey) const;
    // Requires CanCreateCareerCar before the mutation transaction begins.
    native::FECarRecord* CreateCareerCar(std::uint32_t sourceKey) const;
    native::FECarRecord* CarRecord(std::size_t index) const;
    bool IsCarRecordUsed(std::size_t index) const;
    bool IsCareerVehicleRecord(const native::FECarRecord* record) const;
    bool IsCareerVehicleVisible(const native::FECarRecord* record) const;
    native::FECarRecord* FindCarRecordByKey(std::uint32_t key) const;
    bool HasSource(std::uint32_t sourceKey) const;
    native::FECarRecord*
    FindCareerVehicle(std::uint32_t identityA, std::uint32_t identityB, std::uint32_t sourceKey) const;
    void SetCareerVehicleVisible(native::FECarRecord* record, bool visible) const;
    std::uint32_t FirstVisibleCareerVehicleKey(native::FECarRecord* const* excluded, std::size_t excludedCount) const;
    std::size_t FreeCarRecordCount() const;
    std::size_t FreeCustomizationRecordCount() const;
    std::size_t FreeCareerRecordCount() const;

private:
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
