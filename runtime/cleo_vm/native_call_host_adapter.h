#pragma once

#include "native_call_script_execution.h"
#include "../arm64/cleo_arm64_runtime_api.h"

namespace cleomod {
namespace scm_vm {

// Binds portable 0DDE token reads to the runtime host API. script_handle is
// opaque here; the runtime producer owns its layout and parameter semantics.
struct NativeCallHostScriptContext {
    const cleo_arm64_host_api_v1* host_api = nullptr;
    void* script_handle = nullptr;
};

// i/f use read_param(); ref/resi/resf use get_script_variable().
// Returned pointers are kept full-width and are never dereferenced here.
int32_t ReadNativeCallTokenFromHostApi(
    void* context, NativeCallReadKind kind, uint64_t* value);

/*
 * Convenience entry point that connects the bytecode opcode boundary to the
 * host API parameter/variable callbacks. The caller still supplies the
 * game/runtime-specific result writer.
 */
NativeCallScriptExecutionStatus ExecuteLegacyNativeCallOpcodeWithHostApi(
    const uint8_t* bytecode,
    std::size_t bytecode_size,
    uint32_t* instruction_pointer,
    const cleo_arm64_host_api_v1* host_api,
    void* script_handle,
    uintptr_t function_address,
    NativeResultWritebackCallback writeback,
    void* writeback_context);

}  // namespace scm_vm
}  // namespace cleomod
