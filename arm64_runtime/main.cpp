#include <mod/amlmod.h>
#include <android/log.h>

#include "runtime/arm64/aml64_hook_backend.h"
#include "runtime/arm64/gtasa210_process_one_command_hook.h"
#include "runtime/arm64/gtasa210_legacy_native_opcode_dispatcher.h"

MYMOD(net.rusjj.cleomod64, CLEOMod ARM64, 2.0.1.10, yyouki)

BEGIN_DEPLIST()
    ADD_DEPENDENCY_VER(net.rusjj.aml, 1.3.0)
END_DEPLIST()

namespace {

cleomod::arm64::Aml64HookBackend g_hook_backend(aml);
cleomod::arm64::gtasa210::LegacyNativeOpcodeDispatchContext
    g_opcode_dispatch_context;
cleomod::arm64::gtasa210::ProcessOneCommandHook g_process_one_command_hook;

void LogError(const char* message) {
    __android_log_print(ANDROID_LOG_ERROR, "CLEOMod64", "%s", message);
}

}  // namespace

ON_MOD_LOAD() {
    if (!cleomod::arm64::gtasa210::
            InitializeLegacyNativeOpcodeDispatchContext(
                &g_hook_backend, &g_opcode_dispatch_context)) {
        LogError("AML64 opcode dispatch context initialization failed");
        return;
    }

    if (!g_process_one_command_hook.Install(
            &g_hook_backend,
            &cleomod::arm64::gtasa210::HandleLegacyNativeOpcode,
            &g_opcode_dispatch_context)) {
        LogError("GTA SA 2.10 ProcessOneCommand hook installation failed");
        return;
    }

    __android_log_print(
        ANDROID_LOG_INFO, "CLEOMod64",
        "ARM64 native-call opcode adapter loaded (0DD1/0DDE)");
}
