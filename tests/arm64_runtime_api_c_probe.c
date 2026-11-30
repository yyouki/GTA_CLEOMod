#include "../runtime/arm64/cleo_arm64_runtime_api.h"

#include <stddef.h>
#include <stdint.h>

_Static_assert(sizeof(cleo_arm64_data_v1) == 4,
               "SCM VM data words must remain 32-bit.");
_Static_assert(sizeof(uintptr_t) == 8,
               "This C ABI probe must target AArch64.");
_Static_assert(sizeof(cleo_arm64_native_argument_value_v1) == 8,
               "Native argument storage must preserve 64-bit pointers.");
_Static_assert(offsetof(cleo_arm64_runtime_api_v1, capability_flags) == 8,
               "The runtime API header layout changed.");

cleo_arm64_runtime_get_api_v1_fn cleomod_arm64_runtime_api_c_probe(void) {
    return &cleo_arm64_runtime_get_api_v1;
}
