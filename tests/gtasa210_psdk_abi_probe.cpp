#include <aml-psdk/game_sa/Events.h>
#include <aml-psdk/game_sa/engine/RunningScript.h>
#include "runtime/arm64/gtasa210_process_one_command_hook.h"

#include <cstddef>
#include <cstdint>
#include <type_traits>

static_assert(sizeof(void*) == 8, "Expected AArch64 native pointer width");
static_assert(sizeof(tScriptParam) == 4, "SCM values must remain 32-bit");
static_assert(sizeof(CRunningScript) == 0x130,
              "GTA SA 2.10 AArch64 script layout mismatch");
static_assert(std::is_pointer<decltype(CRunningScript::m_pBaseIP)>::value,
              "Script bytecode base must be a native pointer");
static_assert(std::is_pointer<decltype(CRunningScript::m_pCurrentIP)>::value,
              "Script bytecode cursor must be a native pointer");

static void PSDKScriptCommandListener(CRunningScript* script) {
    (void)script;
}

// Compile-only probe: validates the PSDK's ProcessOneCommand before-hook
// declaration and the native script access methods used by the adapter.
extern "C" __attribute__((used)) uintptr_t
cleomod_gtasa210_psdk_abi_probe(CRunningScript* script) {
    Events::scriptCommandEvent.before += &PSDKScriptCommandListener;
    if (script == nullptr) {
        return 0U;
    }

    script->CollectParameters(1);
    tScriptParam* variable = script->GetPointerToScriptVariable(0);
    cleomod::arm64::gtasa210::ProcessOneCommandHook hook;
    (void)hook.installed();
    return reinterpret_cast<uintptr_t>(variable);
}
