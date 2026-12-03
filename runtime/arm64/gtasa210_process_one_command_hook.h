#pragma once

#include "aml64_hook_backend.h"
#include "gtasa210_psdk_script_access.h"

#include <cstdint>

namespace cleomod {
namespace arm64 {
namespace gtasa210 {

constexpr uint16_t kGetLabelAddressOpcode = 0x0AC6U;
constexpr uint16_t kGetFunctionAddressOpcode = 0x0DD1U;
constexpr uint16_t kContextCallOpcode = 0x0DD2U;
constexpr uint16_t kContextSetRegisterOpcode = 0x0DD3U;
constexpr uint16_t kContextGetRegisterOpcode = 0x0DD4U;
constexpr uint16_t kGetPlatformOpcode = 0x0DD5U;
constexpr uint16_t kGetGameVersionOpcode = 0x0DD6U;
constexpr uint16_t kLegacyCallFunctionOpcode = 0x0DDEU;
constexpr uint32_t kGtasa200OrHigherGameVersion = 17U;

// Opcodes (NOT flag already stripped) that the hook offers to the callback.
constexpr bool IsHandledOpcode(uint16_t opcode) noexcept {
    return opcode == kGetLabelAddressOpcode ||
           opcode == kGetFunctionAddressOpcode ||
           (opcode >= kContextCallOpcode && opcode <= kGetGameVersionOpcode) ||
           opcode == kLegacyCallFunctionOpcode;
}

using ProcessOneCommandFunction = int8_t (*)(CRunningScript*);
using CustomOpcodeCallback = bool (*)(
    void* context, CRunningScript* script, uint16_t opcode,
    int8_t* command_result);

/*
 * Installs a process-lifetime hook for GTA SA 2.10's ProcessOneCommand.
 * AML::Hook has no removal handle; the instance must outlive the game process.
 * The callback returns true only when it consumed the command.
 */
class ProcessOneCommandHook final {
public:
    ProcessOneCommandHook() = default;
    ProcessOneCommandHook(const ProcessOneCommandHook&) = delete;
    ProcessOneCommandHook& operator=(const ProcessOneCommandHook&) = delete;

    bool Install(
        const Aml64HookBackend* backend,
        CustomOpcodeCallback callback,
        void* callback_context) noexcept;

    bool installed() const noexcept { return installed_; }

private:
    static int8_t HookThunk(CRunningScript* script) noexcept;
    int8_t Dispatch(CRunningScript* script) noexcept;

    static ProcessOneCommandHook* active_;

    ProcessOneCommandFunction original_ = nullptr;
    CustomOpcodeCallback callback_ = nullptr;
    void* callback_context_ = nullptr;
    bool installed_ = false;
};

}  // namespace gtasa210
}  // namespace arm64
}  // namespace cleomod
