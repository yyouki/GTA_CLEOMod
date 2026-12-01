#include "runtime/arm64/aml64_hook_backend.h"
#include <aml-psdk/game_sa/engine/RunningScript.h>

#include <type_traits>

namespace {

void HookCallback(GlossRegisters*, PHookHandle) {}
void FunctionHookReplacement(void*) {}

using PSDKProcessOneCommandMethod = int8_t (CRunningScript::*)();
static_assert(std::is_same<
    decltype(&CRunningScript::ProcessOneCommand),
    PSDKProcessOneCommandMethod>::value,
    "GTA SA 2.10 PSDK ProcessOneCommand ABI changed");

[[maybe_unused]] void CompileApiSurface(IAML* aml, void* target, uintptr_t address) {
    cleomod::arm64::Aml64HookBackend backend(aml);
    (void)backend.available();
    void* library = backend.get_library_handle("libGTASA.so");
    (void)backend.get_symbol(
        library, "_ZN14CRunningScript17ProcessOneCommandEv");
    void* original = nullptr;
    (void)backend.install_function(
        target, reinterpret_cast<void*>(&FunctionHookReplacement), &original);
    PHookHandle hook = backend.install_inline(target, &HookCallback);
    (void)backend.set_enabled(hook, false);
    (void)backend.remove(hook);
    (void)backend.redirect_register(
        address, address + 4, GlossRegisters::X16, true);
}

} // namespace
