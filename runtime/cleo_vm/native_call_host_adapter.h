#pragma once

#include "native_call_script_execution.h"
#include "../arm64/cleo_arm64_runtime_api.h"

namespace cleomod {
namespace scm_vm {

using NativeCallHostCursorReadCallback = int32_t (*)(
    void* context, void* script_handle, uint32_t* instruction_pointer);
using NativeCallHostCursorWriteCallback = int32_t (*)(
    void* context, void* script_handle, uint32_t instruction_pointer);

struct NativeCallHostCursorAccess {
    NativeCallHostCursorReadCallback read_instruction_pointer = nullptr;
    NativeCallHostCursorWriteCallback write_instruction_pointer = nullptr;
    void* context = nullptr;
};

// Binds portable 0DDE token reads to the runtime host API. script_handle is
// opaque here; the runtime producer owns its layout and parameter semantics.
struct NativeCallHostScriptContext {
    const cleo_arm64_host_api_v1* host_api = nullptr;
    void* script_handle = nullptr;
    uint32_t* instruction_pointer = nullptr;
    const NativeCallHostCursorAccess* cursor_access = nullptr;
    uintptr_t pending_result_destination = 0U;
    uint32_t pending_result_kind = 0U;
};

// i/f use read_param(); ref/resi/resf use get_script_variable().
// Pointers remain full-width. Only the synchronous result writer dereferences
// a destination, and only after matching it to the current resi/resf token.
int32_t ReadNativeCallTokenFromHostApi(
    void* context, NativeCallReadKind kind, uint64_t* value);

/*
 * Synchronous host adapter writeback. It accepts only the exact destination
 * recorded for the current resi/resf token and copies one 32-bit scalar.
 */
int32_t WriteNativeCallResultToHostApi(
    void* context,
    uintptr_t native_destination,
    uint32_t result_kind,
    const cleo_arm64_native_argument_value_v1* result_value);

/*
 * Convenience entry point that connects the bytecode opcode boundary to the
 * host API parameter/variable callbacks. A null result writer selects the
 * synchronous host writeback implementation; a custom writer can be supplied
 * by a game runtime that has stricter script-variable lifetime rules.
 */
NativeCallScriptExecutionStatus ExecuteLegacyNativeCallOpcodeWithHostApi(
    const uint8_t* bytecode,
    std::size_t bytecode_size,
    uint32_t* instruction_pointer,
    const cleo_arm64_host_api_v1* host_api,
    void* script_handle,
    uintptr_t function_address,
    NativeResultWritebackCallback writeback,
    void* writeback_context,
    const NativeCallHostCursorAccess* cursor_access = nullptr);

/*
 * Full opcode operand adapter: consumes the legacy address and image-base
 * flag parameters from the host VM, treats the address operand strictly as
 * a typed kFunction SCM token, and then runs the encoded signature pipeline.
 * add_image_base is rejected until a build-identified AArch64 image-base
 * resolver exists. read_param must advance the same cursor exposed through
 * instruction_pointer.
 */
NativeCallScriptExecutionStatus ExecuteLegacyNativeCallOpcodeFromHostScript(
    const uint8_t* bytecode,
    std::size_t bytecode_size,
    uint32_t* instruction_pointer,
    const cleo_arm64_host_api_v1* host_api,
    void* script_handle,
    NativeResultWritebackCallback writeback,
    void* writeback_context,
    const NativeCallHostCursorAccess* cursor_access = nullptr);

}  // namespace scm_vm
}  // namespace cleomod
