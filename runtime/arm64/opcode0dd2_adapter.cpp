#include "call_context_aarch64.h"

#include <cstdint>

#if defined(__aarch64__)

// The legacy SCM context contains up to 50 32-bit words. Only integer-word
// function signatures and 32-bit-compatible integer returns are supported.
extern "C" void Opcode0DD2_inject(uint32_t* context_words,
                                  int32_t function_token) {
    if (context_words == nullptr) {
        return;
    }
    if (function_token <= 0) {
        context_words[0] = 0;
        return;
    }

    const uintptr_t result =
        cleomod::arm64::CallLegacyIntegerFunctionTokenA64(
            context_words, function_token);
    context_words[0] = static_cast<uint32_t>(result);
}

#endif  // defined(__aarch64__)
