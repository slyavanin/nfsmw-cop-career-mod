#pragma once

#include <NFSMWSDK/Core/GameMemory.h>

#include <type_traits>
#include <utility>

namespace NFSMWSDK
{
// Stores a preferred VA; resolving it requires initialized GameMemory.
// Signature fixes the ABI independently of the argument types at each callsite.
template<class Signature>
class NativeFunction final
{
    static_assert(std::is_pointer_v<Signature> &&
                  std::is_function_v<std::remove_pointer_t<Signature>>);

public:
    constexpr explicit NativeFunction(std::uintptr_t address) : m_address(address) {}

    Signature Get() const
    {
        return GameMemory::GetRebasedFunction<Signature>(m_address);
    }

    template<class... Args>
    auto operator()(Args&&... args) const -> std::invoke_result_t<Signature, Args...>
    {
        return Get()(std::forward<Args>(args)...);
    }

private:
    std::uintptr_t m_address;
};
} // namespace NFSMWSDK
