#pragma once

#include "../cleo_arm64_runtime_api.h"

#if !defined(__aarch64__)
#error "The GTA SA 2.10 PSDK script adapter is AArch64-only"
#endif

#include <aml-psdk/game_sa/engine/RunningScript.h>

#include <cstdint>
#include <type_traits>

namespace cleomod {
namespace arm64 {
namespace gtasa210 {

// GTA SA 2.10's PSDK declares a 0x130-byte AArch64 CRunningScript and keeps
// SCM parameter words at 32 bits even though native pointers are 64 bits.
static_assert(sizeof(void*) == 8, "This adapter requires AArch64 pointers");
static_assert(sizeof(tScriptParam) == sizeof(cleo_arm64_data_v1),
              "PSDK script parameters must remain 32-bit SCM words");
static_assert(sizeof(CRunningScript) == 0x130,
              "Unexpected GTA SA 2.10 AArch64 CRunningScript layout");
static_assert(std::is_same<decltype(CRunningScript::m_pCurrentIP),
                           unsigned char*>::value,
              "The PSDK instruction cursor must be a native pointer");

// These callbacks match the runtime host API. The caller must use them only
// synchronously while the corresponding ProcessOneCommand call is active.
cleo_arm64_data_v1* ReadParam(void* context, void* script_handle) noexcept;
cleo_arm64_data_v1* GetScriptVariable(
    void* context, void* script_handle) noexcept;

}  // namespace gtasa210
}  // namespace arm64
}  // namespace cleomod

extern "C" cleo_arm64_data_v1* cleomod_gtasa210_psdk_read_param(
    void* context, void* script_handle) noexcept;

extern "C" cleo_arm64_data_v1* cleomod_gtasa210_psdk_get_script_variable(
    void* context, void* script_handle) noexcept;
