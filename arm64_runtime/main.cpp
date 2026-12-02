#include <mod/amlmod.h>
#include <android/log.h>
#include <aml-psdk/game_sa/Events.h>

#include "runtime/arm64/aml64_hook_backend.h"
#include "runtime/arm64/gtasa210_process_one_command_hook.h"
#include "runtime/arm64/gtasa210_legacy_native_opcode_dispatcher.h"
#include "runtime/arm64/gtasa210_cleo_script_loader.h"

MYMOD(net.rusjj.cleomod64, CLEOMod ARM64, 2.0.1.10, yyouki)

BEGIN_DEPLIST()
    ADD_DEPENDENCY_VER(net.rusjj.aml, 1.3.0)
END_DEPLIST()

namespace {

cleomod::arm64::Aml64HookBackend g_hook_backend(aml);
cleomod::arm64::gtasa210::LegacyNativeOpcodeDispatchContext
    g_opcode_dispatch_context;
cleomod::arm64::gtasa210::ProcessOneCommandHook g_process_one_command_hook;
cleomod::arm64::gtasa210::Gtasa210CleoScriptLoader g_script_loader;
bool g_script_launch_event_registered = false;
uint32_t g_script_launch_attempts = 0U;

void LogError(const char* message) {
    __android_log_print(ANDROID_LOG_ERROR, "CLEOMod64", "%s", message);
}

void LaunchPreloadedScripts() {
    if (!g_script_launch_event_registered) return;

    ++g_script_launch_attempts;
    if (g_script_loader.LaunchPendingScripts()) {
        Events::gameProcessEvent.after -= &LaunchPreloadedScripts;
        g_script_launch_event_registered = false;
        __android_log_print(
            ANDROID_LOG_INFO, "CLEOMod64",
            "Started %zu/%zu CLEO .csa scripts",
            g_script_loader.started_count(),
            g_script_loader.loaded_count());
        return;
    }

    if (g_script_launch_attempts >= 120U) {
        Events::gameProcessEvent.after -= &LaunchPreloadedScripts;
        g_script_launch_event_registered = false;
        __android_log_print(
            ANDROID_LOG_ERROR, "CLEOMod64",
            "Script startup timed out: started %zu/%zu .csa scripts",
            g_script_loader.started_count(),
            g_script_loader.loaded_count());
    }
}

}  // namespace

ON_MOD_LOAD() {
    if (!cleomod::arm64::gtasa210::
            InitializeLegacyNativeOpcodeDispatchContext(
                &g_hook_backend, &g_script_loader,
                &g_opcode_dispatch_context)) {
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

    if (!g_script_loader.PreloadFromExternalStorage()) {
        LogError("Failed to preload CLEO scripts from /sdcard/cleo/sa");
        return;
    }

    if (g_script_loader.loaded_count() != 0U) {
        g_script_launch_event_registered = true;
        Events::gameProcessEvent.after += &LaunchPreloadedScripts;
    }

    __android_log_print(
        ANDROID_LOG_INFO, "CLEOMod64",
        "ARM64 CLEO runtime loaded: %zu .csa scripts, opcodes 0AC6/0DD1-0DD6/0DDE",
        g_script_loader.loaded_count());
}
