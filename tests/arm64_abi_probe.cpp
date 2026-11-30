#include "../runtime/scm_native_handle_table.h"

#include "../runtime/scm_native_handle_registry.h"

#include <cstddef>
#include <cstdint>
#include <type_traits>

// This file is compiled only as an AArch64 toolchain preflight.
// It does not link CLEOMod or claim that the CLEO runtime is ARM64-compatible.

static_assert(sizeof(void*) == 8, "AArch64 native pointers must be 64-bit");
static_assert(sizeof(uintptr_t) == 8, "uintptr_t must preserve native pointers");
static_assert(sizeof(void (*)()) == 8, "AArch64 function pointers must be 64-bit");
static_assert(sizeof(uint32_t) == 4, "SCM words must remain 32-bit");
static_assert(std::is_unsigned<uintptr_t>::value, "uintptr_t must be unsigned");

extern "C" uintptr_t cleomod_arm64_pointer_abi_probe(
    uintptr_t native_pointer,
    uint32_t scm_word) noexcept {
    // Keep native-pointer width separate from the fixed-width SCM value.
    return native_pointer ^ static_cast<uintptr_t>(scm_word);
}

extern "C" FILE* cleomod_arm64_file_handle_resolve_probe(int32_t token) {
    return cleomod::abi::ResolveScmFileHandle(token);
}

extern "C" FILE* cleomod_arm64_file_handle_take_probe(int32_t token) {
    return cleomod::abi::TakeScmFileHandle(token);
}

extern "C" bool cleomod_arm64_file_handle_store_probe(FILE* file,
                                                       int32_t* token) {
    return token != nullptr &&
           cleomod::abi::StoreScmFileHandle(file, *token);
}
