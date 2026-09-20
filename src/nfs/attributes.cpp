#include "nfs/attributes.hpp"
#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/mw05/executable_profile.hpp"
#include "nfs/mw05/car_model_attributes.hpp"
namespace cpa::nfs
{
using Profile = game::mw05::CarModelAttributes;
AttributeCollectionView AttributeCollectionView::Find(
std::uint32_t type, std::uint32_t key)
{
    if (!GameMemory::MatchesCode(game::address::function::AttribFindCollection, Profile::FindCollectionSignature))
        return AttributeCollectionView{};
    using FindCollection = void*(CPA_CDECL*)(std::uint32_t, std::uint32_t);
    return AttributeCollectionView(
    GameMemory::RebasedFunction<FindCollection>(game::address::function::AttribFindCollection)(type, key));
}
bool AttributeCollectionView::IsValid() const
{
    return GameMemory::IsReadable(m_object, game::layout::AttributeCollectionSize);
}
std::uint32_t AttributeCollectionView::GetKey() const
{
    return IsValid() ? game::Field<std::uint32_t>(m_object, game::layout::AttributeCollectionKey) : 0u;
}
AttributeCollectionView AttributeInstanceView::GetCollection() const
{
    return AttributeCollectionView(
    GameMemory::IsReadable(m_object, game::layout::AttributeInstanceCollectionExtent)
    ? game::Field<void*>(m_object, game::layout::AttributeInstanceCollection)
    : nullptr);
}
bool AttributeInstanceView::AssignCollection(
AttributeCollectionView collection) const
{
    if (
    !GameMemory::IsReadable(m_object, game::layout::AttributeInstanceCollectionExtent) || !collection.IsValid() ||
    !GameMemory::MatchesCode(game::address::function::AttribAssignCollection, profile::kExpectedAttribAssignCollection))
        return false;
    using Assign = void(CPA_THISCALL*)(void*, void*);
    GameMemory::RebasedFunction<Assign>(game::address::function::AttribAssignCollection)(
    m_object, collection.GetNativeObject());
    return true;
}
const std::uint32_t* AttributeInstanceView::Get(
std::uint32_t key, unsigned index) const
{
    if (
    !GetCollection().IsValid() ||
    !GameMemory::MatchesCode(game::address::function::AttributeGet, Profile::GetAttributeSignature))
        return nullptr;
    using GetAttribute = const std::uint32_t*(CPA_THISCALL*)(void*, std::uint32_t, unsigned);
    return GameMemory::RebasedFunction<GetAttribute>(game::address::function::AttributeGet)(m_object, key, index);
}
PVehicleAttributes::PVehicleAttributes(
std::uint32_t key)
{
    if (
    !GameMemory::MatchesCode(
    game::address::function::ConstructPVehicleAttributes, Profile::ConstructPvehicleSignature) ||
    !GameMemory::MatchesCode(game::address::function::DestroyAttributeInstance, Profile::DestroyAttributeSignature))
        return;
    using Construct = void(CPA_THISCALL*)(void*, std::uint32_t, void*, unsigned);
    GameMemory::RebasedFunction<Construct>(game::address::function::ConstructPVehicleAttributes)(
    m_storage.data(), key, nullptr, 0);
    m_constructed = true;
}
PVehicleAttributes::~PVehicleAttributes()
{
    if (!m_constructed)
        return;
    using Destroy = void(CPA_THISCALL*)(void*);
    GameMemory::RebasedFunction<Destroy>(game::address::function::DestroyAttributeInstance)(m_storage.data());
}
} // namespace cpa::nfs
