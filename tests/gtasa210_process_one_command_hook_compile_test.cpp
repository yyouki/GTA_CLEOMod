#include "runtime/arm64/gtasa210_process_one_command_hook.h"

#include <type_traits>

using ExpectedProcessOneCommandMethod = int8_t (CRunningScript::*)();
static_assert(std::is_same<
    decltype(&CRunningScript::ProcessOneCommand),
    ExpectedProcessOneCommandMethod>::value,
    "GTA SA 2.10 ProcessOneCommand PSDK signature changed");

[[maybe_unused]] void CompileProcessOneCommandHookSurface(
    const cleomod::arm64::Aml64HookBackend* backend,
    cleomod::arm64::gtasa210::ProcessOneCommandHook* hook,
    cleomod::arm64::gtasa210::CustomOpcodeCallback callback) {
    if (hook != nullptr) {
        (void)hook->Install(backend, callback, nullptr);
    }
}
