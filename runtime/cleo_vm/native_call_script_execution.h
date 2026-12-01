#pragma once

#include "native_call_execution.h"
#include "native_call_script_adapter.h"

namespace cleomod {
namespace scm_vm {

enum class NativeCallScriptExecutionStatus : uint8_t {
    kOk,
    kInvalidInput,
    kReadFailed,
    kMalformedTokenStream,
    kNullPointer,
    kMarshalFailed,
    kInvalidFunction,
    kInvalidPlan,
    kNativeCallFailed,
    kResultWritebackFailed,
    kCursorSyncFailed
};

using NativeCallInstructionPointerCommitCallback = int32_t (*)(
    void* context, uint32_t instruction_pointer);

// Reads the live script stream in token order, invokes the scalar native
// bridge, then delegates result storage to the same game-specific adapter.
NativeCallScriptExecutionStatus ExecuteLegacyNativeCallFromScript(
    const NativeCallSignature& signature,
    NativeCallTokenReader reader,
    void* reader_context,
    const cleo_arm64_host_api_v1* host_api,
    uintptr_t function_address,
    NativeResultWritebackCallback writeback,
    void* writeback_context);

/*
 * Parses the encoded 0DDE token list at *instruction_pointer, advances past
 * its terminator, then consumes live parameter values through reader.
 * The opcode handler remains responsible for decoding the function operand.
 * On malformed metadata the instruction pointer is unchanged. Once token
 * decoding succeeds the signature bytes are consumed even if a later reader
 * or native-call operation fails.
 */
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
    NativeCallInstructionPointerCommitCallback commit_instruction_pointer = nullptr,
    void* commit_context = nullptr);

}  // namespace scm_vm
}  // namespace cleomod
