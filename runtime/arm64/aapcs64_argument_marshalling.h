#pragma once

#include "cleo_arm64_runtime_api.h"

#include <cstddef>
#include <cstdint>

namespace cleomod {
namespace arm64 {

constexpr size_t kAapcs64ArgumentRegisterCount = 8;
constexpr size_t kAapcs64MaximumArgumentCount = 50;
constexpr size_t kAapcs64MaximumStackSlots =
    kAapcs64MaximumArgumentCount - kAapcs64ArgumentRegisterCount;

enum class Aapcs64CallStatus : int32_t {
    kOk = 0,
    kInvalidArguments = 1,
    kTooManyArguments = 2,
    kInvalidArgumentKind = 3,
    kInvalidResultKind = 4,
    kInvalidFunction = 5,
    kBridgeFailure = 6
};

/*
 * GPR and SIMD/FP argument allocation use independent register banks.
 * Each spilled scalar occupies one 8-byte stack slot under AAPCS64.
 */
struct Aapcs64CallFrame {
    uint64_t gpr[kAapcs64ArgumentRegisterCount];
    uint32_t fpr[kAapcs64ArgumentRegisterCount];
    uint64_t stack_slots[kAapcs64MaximumStackSlots];
    uint32_t stack_slot_count;
};

/* Host-testable argument classifier; it does not invoke native code. */
Aapcs64CallStatus BuildAapcs64CallFrame(
    const cleo_arm64_native_argument_v1* arguments,
    uint32_t argument_count,
    Aapcs64CallFrame* frame);

#if defined(__aarch64__)
/*
 * Scalar-only bridge: I32/U32/F32/pointer args and matching scalar returns.
 * Pass nullptr for result when the native return value is ignored.
 * F64, vectors, aggregates, HFA/HVA and variadic calls are unsupported.
 */
Aapcs64CallStatus CallAapcs64TypedNative(
    uintptr_t function_address,
    const cleo_arm64_native_argument_v1* arguments,
    uint32_t argument_count,
    cleo_arm64_native_result_v1* result);
#endif

}  // namespace arm64
}  // namespace cleomod

#if defined(__aarch64__)
extern "C" int32_t cleomod_arm64_host_call_native_aapcs64(
    void* context,
    uintptr_t function_address,
    const cleo_arm64_native_argument_v1* arguments,
    uint32_t argument_count,
    cleo_arm64_native_result_v1* result);
#endif
