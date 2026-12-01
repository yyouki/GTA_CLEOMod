#include "runtime/arm64/aml64_hook_backend.h"

namespace {

void HookCallback(GlossRegisters*, PHookHandle) {}

void CompileApiSurface(AML* aml, void* target, uintptr_t address) {
    cleomod::arm64::Aml64HookBackend backend(aml);
    (void)backend.available();
    PHookHandle hook = backend.install_inline(target, &HookCallback);
    (void)backend.set_enabled(hook, false);
    (void)backend.remove(hook);
    (void)backend.redirect_register(
        address, address + 4, GlossRegisters::X16, true);
}

} // namespace
