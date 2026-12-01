#include "native_call_script_execution.h"

#include "native_call_signature.h"

#include <limits>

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

NativeCallScriptExecutionStatus ExecuteLegacyNativeCallOpcode(
    const uint8_t* bytecode,
    std::size_t bytecode_size,
    uint32_t* instruction_pointer,
    NativeCallTokenReader reader,
    void* reader_context,
    const cleo_arm64_host_api_v1* host_api,
    uintptr_t function_address,
    NativeResultWritebackCallback writeback,
    void* writeback_context,
    NativeCallInstructionPointerCommitCallback commit_instruction_pointer,
    void* commit_context) {
    if (bytecode == nullptr || instruction_pointer == nullptr ||
        reader == nullptr || host_api == nullptr ||
        host_api->call_native == nullptr) {
        return NativeCallScriptExecutionStatus::kInvalidInput;
    }
    if (function_address == 0U) {
        return NativeCallScriptExecutionStatus::kInvalidFunction;
    }

    const SignatureDecodeResult decoded = DecodeLegacyNativeCallSignature(
        bytecode, bytecode_size, static_cast<std::size_t>(*instruction_pointer));
    if (decoded.status != SignatureDecodeStatus::kOk ||
        decoded.next_offset > std::numeric_limits<uint32_t>::max()) {
        return NativeCallScriptExecutionStatus::kMalformedTokenStream;
    }

    // Consume the token list before the adapter starts reading parameters.
    *instruction_pointer = static_cast<uint32_t>(decoded.next_offset);
    if (commit_instruction_pointer != nullptr &&
        commit_instruction_pointer(commit_context, *instruction_pointer) != 0) {
        return NativeCallScriptExecutionStatus::kCursorSyncFailed;
    }
    return ExecuteLegacyNativeCallFromScript(
        decoded.signature, reader, reader_context, host_api,
        function_address, writeback, writeback_context);
}

}  // namespace scm_vm
}  // namespace cleomod
