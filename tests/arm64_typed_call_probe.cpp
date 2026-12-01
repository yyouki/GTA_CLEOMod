#include "../runtime/arm64/aapcs64_argument_marshalling.h"

#include <cstdint>
#include <type_traits>

static_assert(sizeof(uintptr_t) == 8,
              "This probe must be compiled for AArch64.");
static_assert(std::is_same<
                  decltype(&cleomod::arm64::BuildAapcs64CallFrame),
                  cleomod::arm64::Aapcs64CallStatus (*)(
                      const cleo_arm64_native_argument_v1*, uint32_t,
                      cleomod::arm64::Aapcs64CallFrame*)>::value,
              "AAPCS64 argument classifier signature changed.");
static_assert(std::is_same<
                  decltype(&cleomod_arm64_host_call_native_aapcs64),
                  decltype(cleo_arm64_host_api_v1::call_native)>::value,
              "Typed call adapter must match the host API callback.");

extern "C" int32_t cleomod_arm64_typed_call_probe(
    void* context,
    uintptr_t function_address,
    const cleo_arm64_native_argument_v1* arguments,
    uint32_t argument_count,
    cleo_arm64_native_result_v1* result) {
    return cleomod_arm64_host_call_native_aapcs64(
        context, function_address, arguments, argument_count, result);
}
