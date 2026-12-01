#pragma once

#include "aml64_hook_backend.h"
#include "gtasa210_psdk_script_access.h"
#include "gtasa210_process_one_command_hook.h"

namespace cleomod {
namespace arm64 {
namespace gtasa210 {

struct LegacyNativeOpcodeDispatchContext {
    const Aml64HookBackend* backend = nullptr;
    cleo_arm64_host_api_v1 host_api = {};
};

/*
 * Initializes the PSDK parameter callbacks and AAPCS64 native-call bridge.
 * The context and backend must remain alive for the process lifetime.
 */
bool InitializeLegacyNativeOpcodeDispatchContext(
    const Aml64HookBackend* backend,
    LegacyNativeOpcodeDispatchContext* context) noexcept;

/*
 * Handles CLEO 0DD1 (symbol -> typed function handle) and 0DDE
 * (typed native call). Returns false only for opcodes not owned by this
 * adapter. Malformed bytecode terminates the current script fail-closed.
 */
bool HandleLegacyNativeOpcode(
    void* context,
    CRunningScript* script,
    uint16_t opcode,
    int8_t* command_result) noexcept;

}  // namespace gtasa210
}  // namespace arm64
}  // namespace cleomod
