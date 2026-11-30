#include "call_context_aarch64.h"

#include "../../runtime/scm_native_handle_registry.h"

#if !defined(__aarch64__)
#error "call_context_aarch64.cpp must only be built for AArch64"
#endif

namespace cleomod {
namespace arm64 {

extern "C" uintptr_t cleomod_call_integer_context_a64(
    const uintptr_t* arguments,
    uintptr_t function_address);

uintptr_t CallLegacyIntegerContextA64(const uint32_t* context_words,
                                      uintptr_t function_address) {
    if (context_words == nullptr || function_address == 0) {
        return 0;
    }

    uintptr_t widened_arguments[kLegacyCallContextWordCount] = {};

    // Preserve every context word as an integer. Without per-argument type
    // metadata, resolving a value that happens to resemble a live handle or
    // virtual address could silently turn an ordinary integer into a pointer.
    // Pointer-bearing and floating-point signatures use the typed runtime API.
    for (size_t i = 0; i < kLegacyCallContextWordCount; ++i) {
        widened_arguments[i] = static_cast<uintptr_t>(context_words[i]);
    }

    return cleomod_call_integer_context_a64(
        widened_arguments, function_address);
}

uintptr_t CallLegacyIntegerFunctionTokenA64(const uint32_t* context_words,
                                             int32_t function_token) {
    const uintptr_t function_address = reinterpret_cast<uintptr_t>(
        ::cleomod::abi::ResolveScmNativeHandle(
            cleomod::abi::NativeHandleKind::kFunction,
            function_token));

    if (function_address == 0) {
        return 0;
    }

    return CallLegacyIntegerContextA64(context_words, function_address);
}

}  // namespace arm64
}  // namespace cleomod
