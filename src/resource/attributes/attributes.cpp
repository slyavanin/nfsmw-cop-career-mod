#include "resource/attributes/attributes.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"
#include "platform/mw05/executable_profile.hpp"
#include "platform/mw05/car_model_attributes.hpp"

namespace cpa::nfs
{
using Profile = game::mw05::CarModelAttributes;

AttributeCollectionView AttributeCollectionView::Find(std::uint32_t type, std::uint32_t key)
{
    if (!GameMemory::MatchesCode(game::address::function::AttribFindCollection, Profile::FindCollectionSignature))
    {
        return AttributeCollectionView{};
    }
    using FindCollection = native::AttributeCollection*(CPA_CDECL*)(std::uint32_t, std::uint32_t);
    return AttributeCollectionView(
        reinterpret_cast<native::AttributeCollection*>(GameMemory::GetRebasedFunction<FindCollection>(
            game::address::function::AttribFindCollection
        )(type, key))
    );
}

bool AttributeCollectionView::IsValid() const
{
    return GameMemory::IsReadable(m_object, game::layout::AttributeCollectionSize);
}

std::uint32_t AttributeCollectionView::GetKey() const
{
    return IsValid() ? game::GetField<std::uint32_t>(m_object, game::layout::AttributeCollectionKey) : 0u;
}

AttributeCollectionView AttributeInstanceView::GetCollection() const
{
    return AttributeCollectionView(
        reinterpret_cast<native::AttributeCollection*>(GameMemory::IsReadable(
                                                           m_object,
                                                           game::layout::AttributeInstanceCollectionExtent
                                                       )
                                                           ? game::GetField<native::AttributeCollection*>(
                                                               m_object,
                                                               game::layout::AttributeInstanceCollection
                                                           )
                                                           : nullptr)
    );
}

bool AttributeInstanceView::AssignCollection(AttributeCollectionView collection) const
{
    if (!GameMemory::IsReadable(m_object, game::layout::AttributeInstanceCollectionExtent) || !collection.IsValid() || !
        GameMemory::MatchesCode(
            game::address::function::AttribAssignCollection,
            profile::kExpectedAttribAssignCollection
        ))
    {
        return false;
    }
    using Assign = void(CPA_THISCALL*)(native::AttributeInstance*, native::AttributeCollection*);
    GameMemory::GetRebasedFunction<Assign>(game::address::function::AttribAssignCollection)(
        m_object,
        collection.GetNativeObject()
    );
    return true;
}

const std::uint32_t* AttributeInstanceView::Get(std::uint32_t key, unsigned index) const
{
    if (!GetCollection().IsValid() || !GameMemory::MatchesCode(
            game::address::function::AttributeGet,
            Profile::GetAttributeSignature
        ))
    {
        return nullptr;
    }
    using GetAttribute = const std::uint32_t*(CPA_THISCALL*)(native::AttributeInstance*, std::uint32_t, unsigned);
    return GameMemory::GetRebasedFunction<GetAttribute>(game::address::function::AttributeGet)(m_object, key, index);
}
} // namespace cpa::nfs
