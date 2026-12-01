#include "runtime/cleo_vm/scm_mutex_variable_store.h"

#include <cassert>
#include <cstdint>

int main() {
    cleomod::scm_vm::ScmMutexVariableStore store;

    assert(store.Get(10U) == 0U);
    assert(store.Set(10U, 0x12345678U));
    assert(store.Get(10U) == 0x12345678U);
    assert(store.Set(10U, 0x87654321U));
    assert(store.Get(10U) == 0x87654321U);

    assert(store.Set(11U, 7U));
    assert(store.Get(11U) == 7U);
    assert(store.Get(10U) == 0x87654321U);

    assert(store.Set(0U, 99U));
    assert(store.Get(0U) == 99U);
    assert(store.Set(12U, 0U));
    assert(store.Get(12U) == 0U);

    store.Clear();
    assert(store.Get(10U) == 0U);
    assert(store.Get(11U) == 0U);
    return 0;
}
