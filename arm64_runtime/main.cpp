#include <mod/amlmod.h>
#include <android/log.h>
#include <aml-psdk/game_sa/Events.h>
#include <cstdio>

#include "runtime/arm64/aml64_hook_backend.h"
#include "runtime/arm64/gtasa210_process_one_command_hook.h"
#include "runtime/arm64/gtasa210_legacy_native_opcode_dispatcher.h"
#include "runtime/arm64/gtasa210_cleo_script_loader.h"
#include "runtime/arm64/gtasa210_game_build_id.h"
#include "runtime/arm64/gtasa210_script_lifecycle_hooks.h"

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
cleomod::arm64::gtasa210::Gtasa210ScriptLifecycleHooks g_script_lifecycle_hooks;
bool g_script_launch_event_registered = false;
uint32_t g_script_launch_attempts = 0U;

void LogError(const char* message) {
    __android_log_print(ANDROID_LOG_ERROR, "CLEOMod64", "%s", message);
}

cleomod::scm_vm::ScmGameVersionInfo ReadGameVersionInfo() {
    cleomod::scm_vm::ScmGameVersionInfo info;
    if (aml != nullptr) {
        const char* name = aml->GetAppVersionName();
        if (name != nullptr) info.version_name = name;
        info.version_code = aml->GetAppVersionCode();
    }
    std::FILE* file = std::fopen("/proc/self/cmdline", "rb");
    if (file != nullptr) {
        char buffer[256] = {};
        const std::size_t size = std::fread(buffer, 1U, sizeof(buffer) - 1U, file);
        std::fclose(file);
        info.package_name = cleomod::scm_vm::ParseProcessCmdline(buffer, size);
    }
    return info;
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
    char game_build_id[129] = {};
    if (!cleomod::arm64::gtasa210::IsSupportedLoadedGameBuild(
            game_build_id, sizeof(game_build_id))) {
        if (game_build_id[0] == '\0') {
            LogError("Unable to read libGTASA.so GNU build ID; refusing to install game hooks");
        } else {
            __android_log_print(
                ANDROID_LOG_ERROR, "CLEOMod64",
                "Unsupported libGTASA.so build ID %s; add a device-verified ID to CLEOMOD_GTASA210_SUPPORTED_BUILD_IDS",
                game_build_id);
        }
        return;
    }

    if (!cleomod::arm64::gtasa210::
            InitializeLegacyNativeOpcodeDispatchContext(
                &g_hook_backend, &g_script_loader,
                &g_opcode_dispatch_context)) {
        LogError("AML64 opcode dispatch context initialization failed");
        return;
    }

    g_opcode_dispatch_context.game_version = ReadGameVersionInfo();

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

    if (!g_script_lifecycle_hooks.Install(&g_hook_backend, &g_script_loader)) {
        LogError("GTA SA script lifecycle hooks unavailable; refusing to launch .csa scripts");
        return;
    }

    if (g_script_loader.loaded_count() != 0U) {
        g_script_launch_event_registered = true;
        Events::gameProcessEvent.after += &LaunchPreloadedScripts;
    }

    __android_log_print(
        ANDROID_LOG_INFO, "CLEOMod64",
        "ARM64 CLEO runtime loaded: %zu .csa scripts, opcodes 0AC6/0DD1-0DDE; lifecycle hooks active",
        g_script_loader.loaded_count());
}
