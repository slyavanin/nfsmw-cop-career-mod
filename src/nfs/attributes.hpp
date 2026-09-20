#pragma once
#include <array>
#include <cstdint>
namespace cpa::nfs
{
class AttributeCollectionView final
{
public:
    explicit AttributeCollectionView(
    void* object = nullptr) :
        m_object(object)
    {
    }
    static AttributeCollectionView Find(std::uint32_t type, std::uint32_t key);
    bool IsValid() const;
    std::uint32_t GetKey() const;
    void* GetNativeObject() const
    {
        return m_object;
    }

private:
    void* m_object;
};
class AttributeInstanceView final
{
public:
    explicit AttributeInstanceView(
    void* object) :
        m_object(object)
    {
    }
    AttributeCollectionView GetCollection() const;
    bool AssignCollection(AttributeCollectionView collection) const;
    const std::uint32_t* Get(std::uint32_t key, unsigned index) const;

private:
    void* m_object;
};
// Owns a constructed Attrib::Gen::pvehicle instance. Native references must
// be released exactly once; borrowed attribute instances are never destroyed.
class PVehicleAttributes final
{
public:
    explicit PVehicleAttributes(std::uint32_t key);
    ~PVehicleAttributes();
    PVehicleAttributes(const PVehicleAttributes&) = delete;
    PVehicleAttributes& operator=(const PVehicleAttributes&) = delete;
    AttributeInstanceView GetInstance()
    {
        return AttributeInstanceView(m_constructed ? m_storage.data() : nullptr);
    }

private:
    alignas(4) std::array<std::uint8_t, 0x14> m_storage{};
    bool m_constructed = false;
};
} // namespace cpa::nfs
