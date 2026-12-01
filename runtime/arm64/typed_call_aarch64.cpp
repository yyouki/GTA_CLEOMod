#include "aapcs64_argument_marshalling.h"

#include <cstring>

#if !defined(__aarch64__)
#error "typed_call_aarch64.cpp must only be built for AArch64"
#endif

namespace cleomod {
namespace arm64 {

extern "C" int32_t cleomod_aapcs64_call_raw(
    const uint64_t* gpr_values,
    const uint32_t* fpr_values,
    const uint64_t* stack_values,
    uint64_t stack_slot_count,
    uintptr_t function_address,
    uint64_t* integer_result,
    uint32_t* floating_result);

Aapcs64CallStatus CallAapcs64TypedNative(
    uintptr_t function_address,
    const cleo_arm64_native_argument_v1* arguments,
    uint32_t argument_count,
    cleo_arm64_native_result_v1* result) {
    if (function_address == 0U) {
        return Aapcs64CallStatus::kInvalidFunction;
    }

    if (result != nullptr &&
        (result->reserved != 0U ||
         (result->kind != CLEO_ARM64_ARGUMENT_I32 &&
          result->kind != CLEO_ARM64_ARGUMENT_U32 &&
          result->kind != CLEO_ARM64_ARGUMENT_F32 &&
          result->kind != CLEO_ARM64_ARGUMENT_POINTER))) {
        return Aapcs64CallStatus::kInvalidResultKind;
    }

    Aapcs64CallFrame frame = {};
    const Aapcs64CallStatus marshal_status =
        BuildAapcs64CallFrame(arguments, argument_count, &frame);
    if (marshal_status != Aapcs64CallStatus::kOk) {
        return marshal_status;
    }

    uint64_t integer_result = 0;
    uint32_t floating_result = 0;
    const int32_t bridge_status = cleomod_aapcs64_call_raw(
        frame.gpr,
        frame.fpr,
        frame.stack_slots,
        frame.stack_slot_count,
        function_address,
        &integer_result,
        &floating_result);
    if (bridge_status != 0) {
        return Aapcs64CallStatus::kBridgeFailure;
    }

    if (result == nullptr) {
        return Aapcs64CallStatus::kOk;
    }

    switch (result->kind) {
        case CLEO_ARM64_ARGUMENT_I32:
            result->value.i32 = static_cast<int32_t>(integer_result);
            break;
        case CLEO_ARM64_ARGUMENT_U32:
            result->value.u32 = static_cast<uint32_t>(integer_result);
            break;
        case CLEO_ARM64_ARGUMENT_POINTER:
            result->value.pointer = static_cast<uintptr_t>(integer_result);
            break;
        case CLEO_ARM64_ARGUMENT_F32:
            std::memcpy(&result->value.f32, &floating_result,
                        sizeof(floating_result));
            break;
        default:
            return Aapcs64CallStatus::kInvalidResultKind;
    }
    return Aapcs64CallStatus::kOk;
}

}  // namespace arm64
}  // namespace cleomod

extern "C" int32_t cleomod_arm64_host_call_native_aapcs64(
    void* context,
    uintptr_t function_address,
    const cleo_arm64_native_argument_v1* arguments,
    uint32_t argument_count,
    cleo_arm64_native_result_v1* result) {
    (void)context;
    return static_cast<int32_t>(cleomod::arm64::CallAapcs64TypedNative(
        function_address, arguments, argument_count, result));
}
