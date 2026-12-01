#pragma once

#include "native_call_script_adapter.h"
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

}  // namespace scm_vm
}  // namespace cleomod
