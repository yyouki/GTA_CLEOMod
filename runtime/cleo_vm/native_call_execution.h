#pragma once

#include "native_call_marshalling.h"

namespace cleomod {
namespace scm_vm {

// The adapter owns script-variable validation and result storage. This
// callback receives a borrowed result-value pointer and must finish copying
// it before returning. Return zero only after a successful typed write.
typedef int32_t (*NativeResultWritebackCallback)(
    void* context,
    uintptr_t native_destination,
    uint32_t result_kind,
    const cleo_arm64_native_argument_value_v1* result_value);

enum class NativeCallExecutionStatus : uint8_t {
    kOk,
    kInvalidInput,
    kInvalidFunction,
    kInvalidPlan,
    kNativeCallFailed,
    kResultWritebackFailed
};

/*
 * Invokes the runtime host API synchronously and then delegates typed result
 * storage to the game adapter. The function never dereferences the script
 * destination itself and never writes a result after a failed native call.
 */
NativeCallExecutionStatus ExecuteLegacyNativeCall(
    const cleo_arm64_host_api_v1* host_api,
    uintptr_t function_address,
    const NativeCallPlan& plan,
    NativeResultWritebackCallback writeback,
    void* writeback_context);

}  // namespace scm_vm
}  // namespace cleomod
