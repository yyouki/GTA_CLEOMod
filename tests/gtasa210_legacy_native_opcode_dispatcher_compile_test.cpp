#include "runtime/arm64/gtasa210_legacy_native_opcode_dispatcher.h"

static_assert(cleomod::arm64::gtasa210::kGetLabelAddressOpcode == 0x0AC6U);
static_assert(cleomod::arm64::gtasa210::kGetFunctionAddressOpcode == 0x0DD1U);
static_assert(cleomod::arm64::gtasa210::kContextCallOpcode == 0x0DD2U);
static_assert(cleomod::arm64::gtasa210::kContextSetRegisterOpcode == 0x0DD3U);
static_assert(cleomod::arm64::gtasa210::kContextGetRegisterOpcode == 0x0DD4U);
static_assert(cleomod::arm64::gtasa210::kGetPlatformOpcode == 0x0DD5U);
static_assert(cleomod::arm64::gtasa210::kGetGameVersionOpcode == 0x0DD6U);
static_assert(cleomod::arm64::gtasa210::kLegacyCallFunctionOpcode == 0x0DDEU);

[[maybe_unused]] void CompileLegacyNativeOpcodeDispatcherSurface(
    const cleomod::arm64::Aml64HookBackend* backend,
    cleomod::arm64::gtasa210::LegacyNativeOpcodeDispatchContext* context,
    CRunningScript* script) {
    (void)cleomod::arm64::gtasa210::
        InitializeLegacyNativeOpcodeDispatchContext(backend, nullptr, context);
    int8_t result = 0;
    (void)cleomod::arm64::gtasa210::HandleLegacyNativeOpcode(
        context, script,
        cleomod::arm64::gtasa210::kGetFunctionAddressOpcode, &result);
}
