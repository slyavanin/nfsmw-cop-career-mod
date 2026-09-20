#pragma once
#include "platform/mw05/types.hpp"
#include <array>
#include <cstdint>
namespace cpa::nfs
{
class AttributeCollectionView final
{
public:
    explicit AttributeCollectionView(
    native::AttributeCollection* object = nullptr) :
        m_object(object)
    {
    }
    static AttributeCollectionView Find(std::uint32_t type, std::uint32_t key);
    bool IsValid() const;
    std::uint32_t GetKey() const;
    native::AttributeCollection* GetNativeObject() const
    {
        return m_object;
    }

private:
    native::AttributeCollection* m_object;
};
class AttributeInstanceView final
{
public:
    explicit AttributeInstanceView(
    native::AttributeInstance* object) :
        m_object(object)
    {
    }
    AttributeCollectionView GetCollection() const;
    bool AssignCollection(AttributeCollectionView collection) const;
    const std::uint32_t* Get(std::uint32_t key, unsigned index) const;

private:
    native::AttributeInstance* m_object;
};
} // namespace cpa::nfs
