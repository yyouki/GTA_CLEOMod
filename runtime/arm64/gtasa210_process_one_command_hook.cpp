#include "gtasa210_process_one_command_hook.h"

#include "../cleo_vm/scm_bytecode_view.h"

namespace cleomod {
namespace arm64 {
namespace gtasa210 {

ProcessOneCommandHook* ProcessOneCommandHook::active_ = nullptr;

bool ProcessOneCommandHook::Install(
    const Aml64HookBackend* backend,
    CustomOpcodeCallback callback,
    void* callback_context) noexcept {
    if (installed_ || backend == nullptr || !backend->available() ||
        callback == nullptr || active_ != nullptr) {
        return false;
    }

    void* library = backend->get_library_handle("libGTASA.so");
    if (library == nullptr) {
        return false;
    }

    const uintptr_t target = backend->get_symbol(
        library, "_ZN14CRunningScript17ProcessOneCommandEv");
    if (target == 0U) {
        return false;
    }

    callback_ = callback;
    callback_context_ = callback_context;
    active_ = this;

    void* original = nullptr;
    const bool hooked = backend->install_function(
        reinterpret_cast<void*>(target),
        reinterpret_cast<void*>(&ProcessOneCommandHook::HookThunk),
        &original);
    if (!hooked || original == nullptr) {
        active_ = nullptr;
        callback_ = nullptr;
        callback_context_ = nullptr;
        return false;
    }

    original_ = reinterpret_cast<ProcessOneCommandFunction>(original);
    installed_ = true;
    return true;
}

int8_t ProcessOneCommandHook::HookThunk(CRunningScript* script) noexcept {
    ProcessOneCommandHook* hook = active_;
    if (hook == nullptr || hook->original_ == nullptr) {
        return 0;
    }
    return hook->Dispatch(script);
}

int8_t ProcessOneCommandHook::Dispatch(CRunningScript* script) noexcept {
    if (script != nullptr && callback_ != nullptr) {
        scm_vm::ScmBytecodeView view;
        if (ResolveScriptBytecodeView(script, &view) ==
            scm_vm::ScmBytecodeViewStatus::kOk) {
            uint16_t opcode = 0U;
            if (scm_vm::ReadScmOpcodeAtCurrentIP(view, &opcode) ==
                    scm_vm::ScmOpcodeReadStatus::kOk &&
                (opcode == kGetLabelAddressOpcode ||
                 opcode == kGetFunctionAddressOpcode ||
                 (opcode >= kContextCallOpcode &&
                  opcode <= kGetGameVersionOpcode) ||
                 opcode == kLegacyCallFunctionOpcode)) {
                int8_t command_result = 0;
                if (callback_(
                        callback_context_, script, opcode,
                        &command_result)) {
                    return command_result;
                }
            }
        }
    }

    // Unknown or unconsumed commands retain the original GTA dispatcher.
    return original_(script);
}

}  // namespace gtasa210
}  // namespace arm64
}  // namespace cleomod
