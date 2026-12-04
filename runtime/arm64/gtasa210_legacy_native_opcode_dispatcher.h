#pragma once

#include "aml64_hook_backend.h"
#include "gtasa210_psdk_script_access.h"
#include "gtasa210_process_one_command_hook.h"
#include "../cleo_vm/utility_opcode_execution.h"

namespace cleomod {
namespace arm64 {
namespace gtasa210 {

class Gtasa210CleoScriptLoader;

struct LegacyNativeOpcodeDispatchContext {
    const Aml64HookBackend* backend = nullptr;
    Gtasa210CleoScriptLoader* script_loader = nullptr;
    cleo_arm64_host_api_v1 host_api = {};
    scm_vm::ScmMemoryAccess memory_access = {};
    scm_vm::ScmGameVersionInfo game_version;
};

/*
 * Initializes the PSDK parameter callbacks and AAPCS64 native-call bridge.
 * The context and backend must remain alive for the process lifetime.
 */
bool InitializeLegacyNativeOpcodeDispatchContext(
    const Aml64HookBackend* backend,
    Gtasa210CleoScriptLoader* script_loader,
    LegacyNativeOpcodeDispatchContext* context) noexcept;

/*
 * Handles CLEO 0AC6, 0DD1-0DDE: symbol handles, context calls/registers,
 * platform/game version queries, bounded memory access, extended game version,
 * mutex variables and typed native calls. 0DD7 and 0DDA fail closed.
 * only for scripts owned by the external loader; false leaves the original
 * game dispatcher in control. Malformed owned-script bytecode fails closed.
 */
bool HandleLegacyNativeOpcode(
    void* context,
    CRunningScript* script,
    uint16_t opcode,
    int8_t* command_result) noexcept;

}  // namespace gtasa210
}  // namespace arm64
}  // namespace cleomod
