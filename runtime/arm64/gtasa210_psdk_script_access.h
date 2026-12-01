#pragma once

#include "cleo_arm64_runtime_api.h"
#include "../cleo_vm/native_call_host_adapter.h"
#include "../cleo_vm/scm_bytecode_view.h"

#if !defined(__aarch64__)
#error "The GTA SA 2.10 PSDK script adapter is AArch64-only"
#endif

#include <aml-psdk/game_sa/engine/RunningScript.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace cleomod {
namespace arm64 {
namespace gtasa210 {

static_assert(sizeof(void*) == 8, "This adapter requires AArch64 pointers");
static_assert(sizeof(tScriptParam) == sizeof(cleo_arm64_data_v1),
              "PSDK script parameters must remain 32-bit SCM words");
static_assert(sizeof(CRunningScript) == 0x130,
              "Unexpected GTA SA 2.10 AArch64 CRunningScript layout");
static_assert(std::is_same<decltype(CRunningScript::m_pCurrentIP),
                           unsigned char*>::value,
              "The PSDK instruction cursor must be a native pointer");

cleo_arm64_data_v1* ReadParam(void* context, void* script_handle) noexcept;
cleo_arm64_data_v1* GetScriptVariable(
    void* context, void* script_handle) noexcept;

/* Resolves only PSDK-known, bounded main or streamed-script bytecode regions. */
scm_vm::ScmBytecodeViewStatus ResolveScriptBytecodeView(
    CRunningScript* script, scm_vm::ScmBytecodeView* view) noexcept;

struct ScriptCursorContext {
    const uint8_t* bytecode_begin = nullptr;
    size_t bytecode_size = 0U;
};

int32_t ReadInstructionPointer(
    void* context, void* script_handle, uint32_t* instruction_pointer) noexcept;
int32_t WriteInstructionPointer(
    void* context, void* script_handle, uint32_t instruction_pointer) noexcept;

void InitializeScriptCursorAccess(
    const scm_vm::ScmBytecodeView& view,
    ScriptCursorContext* context,
    scm_vm::NativeCallHostCursorAccess* cursor_access) noexcept;

}  // namespace gtasa210
}  // namespace arm64
}  // namespace cleomod

extern "C" cleo_arm64_data_v1* cleomod_gtasa210_psdk_read_param(
    void* context, void* script_handle) noexcept;
extern "C" cleo_arm64_data_v1* cleomod_gtasa210_psdk_get_script_variable(
    void* context, void* script_handle) noexcept;
