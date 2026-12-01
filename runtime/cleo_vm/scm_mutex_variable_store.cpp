#include "scm_mutex_variable_store.h"

namespace cleomod {
namespace scm_vm {

bool ScmMutexVariableStore::Set(uint32_t id, uint32_t value) noexcept {
    try {
        std::lock_guard<std::mutex> lock(mutex_);
        values_[id] = value;
        return true;
    } catch (...) {
        return false;
    }
}

uint32_t ScmMutexVariableStore::Get(uint32_t id) const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto iterator = values_.find(id);
    return iterator == values_.end() ? 0U : iterator->second;
}

void ScmMutexVariableStore::Clear() noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    values_.clear();
}

}  // namespace scm_vm
}  // namespace cleomod
