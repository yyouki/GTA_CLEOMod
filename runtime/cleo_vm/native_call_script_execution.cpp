#include "native_call_script_execution.h"

namespace cleomod {
namespace scm_vm {

NativeCallScriptExecutionStatus ExecuteLegacyNativeCallFromScript(
    const NativeCallSignature& signature,
    NativeCallTokenReader reader,
    void* reader_context,
    const cleo_arm64_host_api_v1* host_api,
    uintptr_t function_address,
    NativeResultWritebackCallback writeback,
    void* writeback_context) {
    if (reader == nullptr || host_api == nullptr ||
        host_api->call_native == nullptr) {
        return NativeCallScriptExecutionStatus::kInvalidInput;
    }
    if (function_address == 0U) {
        return NativeCallScriptExecutionStatus::kInvalidFunction;
    }

    NativeCallPlan plan;
    switch (ReadAndPrepareLegacyNativeCall(
        signature, reader, reader_context, &plan)) {
        case NativeCallAdapterStatus::kOk:
            break;
        case NativeCallAdapterStatus::kInvalidInput:
            return NativeCallScriptExecutionStatus::kInvalidInput;
        case NativeCallAdapterStatus::kReadFailed:
            return NativeCallScriptExecutionStatus::kReadFailed;
        case NativeCallAdapterStatus::kMalformedTokenStream:
            return NativeCallScriptExecutionStatus::kMalformedTokenStream;
        case NativeCallAdapterStatus::kNullPointer:
            return NativeCallScriptExecutionStatus::kNullPointer;
        case NativeCallAdapterStatus::kMarshalFailed:
            return NativeCallScriptExecutionStatus::kMarshalFailed;
    }

    switch (ExecuteLegacyNativeCall(
        host_api, function_address, plan, writeback, writeback_context)) {
        case NativeCallExecutionStatus::kOk:
            return NativeCallScriptExecutionStatus::kOk;
        case NativeCallExecutionStatus::kInvalidInput:
            return NativeCallScriptExecutionStatus::kInvalidInput;
        case NativeCallExecutionStatus::kInvalidFunction:
            return NativeCallScriptExecutionStatus::kInvalidFunction;
        case NativeCallExecutionStatus::kInvalidPlan:
            return NativeCallScriptExecutionStatus::kInvalidPlan;
        case NativeCallExecutionStatus::kNativeCallFailed:
            return NativeCallScriptExecutionStatus::kNativeCallFailed;
        case NativeCallExecutionStatus::kResultWritebackFailed:
            return NativeCallScriptExecutionStatus::kResultWritebackFailed;
    }
    return NativeCallScriptExecutionStatus::kInvalidPlan;
}

}  // namespace scm_vm
}  // namespace cleomod
