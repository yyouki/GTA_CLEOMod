#pragma once

#include <cstddef>
#include <cstdint>

namespace cleomod {
namespace arm64 {

// The legacy CLEO 0DD2 injector can supply four ARM32 register words and up
// to 46 stack words, for a maximum of 50 32-bit context values.
constexpr size_t kLegacyCallContextWordCount = 50;

// Calls an AArch64 function using integer arguments widened from the legacy
// 32-bit SCM context. Context words are never guessed to be handles/pointers;
// pointer and floating-point arguments require explicit type metadata.
uintptr_t CallLegacyIntegerContextA64(const uint32_t* context_words,
                                      uintptr_t function_address);

// Resolves an opaque SCM function token before invoking the integer-only
// context bridge. All 50 context words remain integers; pointer-bearing and
// floating-point signatures are not supported by this primitive.
uintptr_t CallLegacyIntegerFunctionTokenA64(const uint32_t* context_words,
                                             int32_t function_token);

}  // namespace arm64
}  // namespace cleomod
