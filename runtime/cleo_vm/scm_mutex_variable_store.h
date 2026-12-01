#pragma once

#include <cstdint>
#include <mutex>
#include <unordered_map>

namespace cleomod {
namespace scm_vm {

// Thread-safe process-wide storage for CLEO SET_MUTEX_VAR / GET_MUTEX_VAR.
class ScmMutexVariableStore final {
public:
    ScmMutexVariableStore() = default;
    ScmMutexVariableStore(const ScmMutexVariableStore&) = delete;
    ScmMutexVariableStore& operator=(const ScmMutexVariableStore&) = delete;

    bool Set(uint32_t id, uint32_t value) noexcept;
    uint32_t Get(uint32_t id) const noexcept;
    void Clear() noexcept;

private:
    mutable std::mutex mutex_;
    std::unordered_map<uint32_t, uint32_t> values_;
};

}  // namespace scm_vm
}  // namespace cleomod
