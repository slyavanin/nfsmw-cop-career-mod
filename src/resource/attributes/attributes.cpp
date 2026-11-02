#include "resource/attributes/attributes.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <NFSMODSDK/Game.MW05/ExecutableProfile.h>
#include <NFSMODSDK/Game.MW05/Abi/CarModelAttributes.h>

namespace cpa::nfs
{
using Profile = mw05::abi::CarModelAttributes;

AttributeCollectionView AttributeCollectionView::Find(std::uint32_t type, std::uint32_t key)
{
    if (!GameMemory::MatchesCode(mw05::address::function::AttribFindCollection, Profile::FindCollectionSignature))
    {
        return AttributeCollectionView{};
    }
    using FindCollection = native::AttributeCollection*(NFSMOD_CDECL*)(std::uint32_t, std::uint32_t);
    return AttributeCollectionView(
        reinterpret_cast<native::AttributeCollection*>(GameMemory::GetRebasedFunction<FindCollection>(
            mw05::address::function::AttribFindCollection
        )(type, key))
    );
}

bool AttributeCollectionView::IsValid() const
{
    return GameMemory::IsReadable(m_object, mw05::layout::AttributeCollectionSize);
}

std::uint32_t AttributeCollectionView::GetKey() const
{
    return IsValid() ? mw05::GetField<std::uint32_t>(m_object, mw05::layout::AttributeCollectionKey) : 0u;
}

AttributeCollectionView AttributeInstanceView::GetCollection() const
{
    return AttributeCollectionView(
        reinterpret_cast<native::AttributeCollection*>(GameMemory::IsReadable(
                                                           m_object,
                                                           mw05::layout::AttributeInstanceCollectionExtent
                                                       )
                                                           ? mw05::GetField<native::AttributeCollection*>(
                                                               m_object,
                                                               mw05::layout::AttributeInstanceCollection
                                                           )
                                                           : nullptr)
    );
}

bool AttributeInstanceView::AssignCollection(AttributeCollectionView collection) const
{
    if (!GameMemory::IsReadable(m_object, mw05::layout::AttributeInstanceCollectionExtent) || !collection.IsValid() || !
        GameMemory::MatchesCode(
            mw05::address::function::AttribAssignCollection,
            mw05::profile::kExpectedAttribAssignCollection
        ))
    {
        return false;
    }
    using Assign = void(NFSMOD_THISCALL*)(native::AttributeInstance*, native::AttributeCollection*);
    GameMemory::GetRebasedFunction<Assign>(mw05::address::function::AttribAssignCollection)(
        m_object,
        collection.GetNativeObject()
    );
    return true;
}

const std::uint32_t* AttributeInstanceView::Get(std::uint32_t key, unsigned index) const
{
    if (!GetCollection().IsValid() || !GameMemory::MatchesCode(
            mw05::address::function::AttributeGet,
            Profile::GetAttributeSignature
        ))
    {
        return nullptr;
    }
    using GetAttribute = const std::uint32_t*(NFSMOD_THISCALL*)(native::AttributeInstance*, std::uint32_t, unsigned);
    return GameMemory::GetRebasedFunction<GetAttribute>(mw05::address::function::AttributeGet)(m_object, key, index);
}
} // namespace cpa::nfs
