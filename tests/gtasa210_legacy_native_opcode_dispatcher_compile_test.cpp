#include "runtime/arm64/gtasa210_legacy_native_opcode_dispatcher.h"

static_assert(cleomod::arm64::gtasa210::kGetFunctionAddressOpcode == 0x0DD1U);
static_assert(cleomod::arm64::gtasa210::kLegacyCallFunctionOpcode == 0x0DDEU);

[[maybe_unused]] void CompileLegacyNativeOpcodeDispatcherSurface(
    const cleomod::arm64::Aml64HookBackend* backend,
    cleomod::arm64::gtasa210::LegacyNativeOpcodeDispatchContext* context,
    CRunningScript* script) {
    (void)cleomod::arm64::gtasa210::
        InitializeLegacyNativeOpcodeDispatchContext(backend, context);
    int8_t result = 0;
    (void)cleomod::arm64::gtasa210::HandleLegacyNativeOpcode(
        context, script,
        cleomod::arm64::gtasa210::kGetFunctionAddressOpcode, &result);
}
