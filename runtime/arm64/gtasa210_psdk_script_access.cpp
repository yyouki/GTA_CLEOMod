#include "gtasa210_psdk_script_access.h"

namespace cleomod {
namespace arm64 {
namespace gtasa210 {

cleo_arm64_data_v1* ReadParam(void* context, void* script_handle) noexcept {
    (void)context;
    if (script_handle == nullptr) {
        return nullptr;
    }

    auto* script = static_cast<CRunningScript*>(script_handle);
    script->CollectParameters(1);

    // The PSDK exposes the game's current one-element parameter buffer.
    return reinterpret_cast<cleo_arm64_data_v1*>(&ScriptParams[0]);
}

cleo_arm64_data_v1* GetScriptVariable(
    void* context, void* script_handle) noexcept {
    (void)context;
    if (script_handle == nullptr) {
        return nullptr;
    }

    auto* script = static_cast<CRunningScript*>(script_handle);
    tScriptParam* variable = script->GetPointerToScriptVariable(0);
    return reinterpret_cast<cleo_arm64_data_v1*>(variable);
}

}  // namespace gtasa210
}  // namespace arm64
}  // namespace cleomod

extern "C" cleo_arm64_data_v1* cleomod_gtasa210_psdk_read_param(
    void* context, void* script_handle) noexcept {
    return cleomod::arm64::gtasa210::ReadParam(context, script_handle);
}

extern "C" cleo_arm64_data_v1* cleomod_gtasa210_psdk_get_script_variable(
    void* context, void* script_handle) noexcept {
    return cleomod::arm64::gtasa210::GetScriptVariable(
        context, script_handle);
}
