#include "native_call_host_adapter.h"

namespace cleomod {
namespace scm_vm {

int32_t ReadNativeCallTokenFromHostApi(
    void* context, NativeCallReadKind kind, uint64_t* value) {
    if (context == nullptr || value == nullptr) return 1;
    auto* script = static_cast<NativeCallHostScriptContext*>(context);
    if (script->host_api == nullptr || script->script_handle == nullptr) {
        return 1;
    }

    switch (kind) {
        case NativeCallReadKind::kI32:
        case NativeCallReadKind::kF32: {
            if (script->host_api->read_param == nullptr) return 1;
            cleo_arm64_data_v1* parameter = script->host_api->read_param(
                script->host_api->context, script->script_handle);
            if (parameter == nullptr) return 1;
            *value = static_cast<uint64_t>(parameter->u);
            return 0;
        }
        case NativeCallReadKind::kPointer:
        case NativeCallReadKind::kResultI32:
        case NativeCallReadKind::kResultF32: {
            if (script->host_api->get_script_variable == nullptr) return 1;
            cleo_arm64_data_v1* variable =
                script->host_api->get_script_variable(
                    script->host_api->context, script->script_handle);
            if (variable == nullptr) return 1;
            *value = static_cast<uint64_t>(
                reinterpret_cast<uintptr_t>(variable));
            return 0;
        }
        default:
            return 1;
    }
}

}  // namespace scm_vm
}  // namespace cleomod
