#include "pursuit/police_pursuit_request_target.hpp"

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/pursuit.hpp"

namespace cpa {
namespace {

using ConstructAiTargetFn =
    void*(CPA_THISCALL*)(void*, void*);
using DestroyAiTargetFn =
    void(CPA_THISCALL*)(void*);

}  // namespace

bool PolicePursuitRequestTarget::BindOwner(
    void* playerSimable) {
    if (!GameMemory::IsReadable(playerSimable)) return false;
    if (IsBoundTo(playerSimable)) return true;

    Reset();
    const auto construct =
        reinterpret_cast<ConstructAiTargetFn>(
            GameMemory::Rebase(
                game::address::function::
                    ConstructAiTarget));
    if (!construct) return false;

    void* target = storage_.data();
    if (construct(target, playerSimable) != target) {
        return false;
    }
    owner_ = playerSimable;
    constructed_ = true;
    return true;
}

void PolicePursuitRequestTarget::Reset() {
    if (!constructed_) {
        owner_ = nullptr;
        return;
    }

    void* target = storage_.data();
    const nfs::AITargetView aiTarget(target);
    if (aiTarget.IsActive()) {
        aiTarget.Clear();
    }
    const auto destroy =
        reinterpret_cast<DestroyAiTargetFn>(
            GameMemory::Rebase(
                game::address::function::
                    DestroyAiTarget));
    if (destroy) {
        destroy(target);
    }
    storage_.fill(0);
    owner_ = nullptr;
    constructed_ = false;
}

void* PolicePursuitRequestTarget::Get() {
    return constructed_ ? storage_.data() : nullptr;
}

const void* PolicePursuitRequestTarget::Get() const {
    return constructed_ ? storage_.data() : nullptr;
}

void* PolicePursuitRequestTarget::Owner() const {
    return owner_;
}

bool PolicePursuitRequestTarget::IsBoundTo(
    void* playerSimable) const {
    return constructed_ &&
        owner_ == playerSimable;
}

}  // namespace cpa
