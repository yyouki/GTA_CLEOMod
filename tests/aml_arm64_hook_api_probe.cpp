#include <mod/amlmod.h>

#include <cstdint>
#include <type_traits>

#if !defined(__aarch64__) || !defined(AML64)
#error "This probe must be compiled with the AML AArch64 interface."
#endif

static_assert(sizeof(decltype(GlossRegisters::regs.x0)) == sizeof(uint64_t),
              "AArch64 X registers must be 64-bit.");
static_assert(sizeof(decltype(GlossRegisters::regs.q0)) == sizeof(double),
              "AArch64 Q registers must expose 64-bit storage.");
static_assert(GlossRegisters::e_reg::X16 == 16,
              "The default AML AArch64 redirect register changed.");

extern "C" PHookHandle cleomod_aml_arm64_hook_api_probe(
    IAML* api,
    void* target,
    HookWithRegistersFn handler) {
    if (api == nullptr || target == nullptr || handler == nullptr) {
        return nullptr;
    }

    PHookHandle hook = api->HookInline(target, handler, false);
    if (hook != nullptr) {
        api->ToggleHook(hook, false);
    }
    return hook;
}

extern "C" void cleomod_aml_arm64_redirect_reg_probe(
    IAML* api,
    uintptr_t source,
    uintptr_t destination) {
    if (api != nullptr) {
        api->RedirectReg(
            source, destination, false, GlossRegisters::e_reg::X16);
    }
}
