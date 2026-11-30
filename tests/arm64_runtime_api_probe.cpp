#include "../runtime/arm64/cleo_arm64_runtime_api.h"

#include <stddef.h>
#include <stdint.h>
#include <type_traits>

static_assert(sizeof(cleo_arm64_data_v1) == sizeof(uint32_t),
              "Existing SCM data words must remain 32-bit.");
static_assert(sizeof(uintptr_t) == 8,
              "The probe must use the AArch64 native pointer width.");
static_assert(sizeof(cleo_arm64_native_argument_value_v1) == 8,
              "Pointer-bearing native call values must hold uintptr_t.");
static_assert(offsetof(cleo_arm64_host_api_v1, context) >= 8,
              "Host API header must begin with size and version.");
static_assert(offsetof(cleo_arm64_runtime_api_v1, capability_flags) == 8,
              "Runtime descriptor layout changed unexpectedly.");

using ResolveScmAddressFn = decltype(cleo_arm64_host_api_v1::resolve_scm_address);
using NativeCallFn = decltype(cleo_arm64_host_api_v1::call_native);
using InitializeFn = decltype(cleo_arm64_runtime_api_v1::initialize);
using LifecycleSubscribeFn =
    decltype(cleo_arm64_runtime_api_v1::subscribe_script_lifecycle);

static_assert(std::is_pointer<ResolveScmAddressFn>::value,
              "SCM address resolver must be a function pointer.");
static_assert(std::is_pointer<NativeCallFn>::value,
              "Typed native call must be a function pointer.");
static_assert(std::is_pointer<InitializeFn>::value,
              "Runtime initialization must be a function pointer.");
static_assert(std::is_pointer<LifecycleSubscribeFn>::value,
              "Script lifecycle subscription must be a function pointer.");

extern "C" cleo_arm64_runtime_get_api_v1_fn
cleomod_arm64_runtime_api_symbol_probe() {
    // The probe emits a relocation for the required exported entry-point name.
    return &cleo_arm64_runtime_get_api_v1;
}

extern "C" uint32_t cleomod_arm64_runtime_api_layout_probe() {
    return static_cast<uint32_t>(sizeof(cleo_arm64_runtime_api_v1)) ^
           static_cast<uint32_t>(sizeof(cleo_arm64_host_api_v1)) ^
           static_cast<uint32_t>(sizeof(cleo_arm64_game_descriptor_v1));
}
