#include "gtasa210_legacy_native_opcode_dispatcher.h"

#include "gtasa210_process_one_command_hook.h"
#include "gtasa210_cleo_script_loader.h"
#include "aapcs64_argument_marshalling.h"
#include "legacy_opcode_parameter_contract.h"

extern "C" void Opcode0DD2_inject(uint32_t* context_words, int32_t function_token);

#include "../cleo_vm/bytecode_cursor.h"
#include "../cleo_vm/native_call_host_adapter.h"
#include "../cleo_vm/native_call_script_execution.h"
#include "../cleo_vm/scm_parameter_decoder.h"
#include "../scm_native_handle_registry.h"

#include <android/log.h>
#include <atomic>
#include <cstring>
#include <string>

namespace cleomod {
namespace arm64 {
namespace gtasa210 {
namespace {

bool IsNumberVariableDestination(scm_vm::ScmParameterType type) {
    return type == scm_vm::ScmParameterType::kGlobalNumberVariable ||
           type == scm_vm::ScmParameterType::kLocalNumberVariable;
}

bool CopySymbolName(
    const scm_vm::ScmParameterOperand& operand,
    char* output,
    std::size_t output_capacity) {
    if (output == nullptr || output_capacity < 2U) {
        return false;
    }

    const uint8_t* source = nullptr;
    std::size_t source_size = 0U;
    switch (operand.type) {
        case scm_vm::ScmParameterType::kStaticShortString:
        case scm_vm::ScmParameterType::kStaticLongString:
        case scm_vm::ScmParameterType::kStaticPascalString:
            source = operand.literal_bytes.data();
            source_size = operand.literal_bytes.size();
            break;
        default:
            // Do not guess how the PSDK stores string-variable memory.
            return false;
    }

    if (source == nullptr || source_size == 0U ||
        source_size >= output_capacity) {
        return false;
    }

    std::size_t length = 0U;
    while (length < source_size && source[length] != 0U) {
        const uint8_t character = source[length];
        if (character < 0x21U || character > 0x7EU) {
            return false;
        }
        ++length;
    }
    if (length == 0U || length >= output_capacity) return false;

    std::memcpy(output, source, length);
    output[length] = '\0';
    return true;
}

void TerminateMalformedScript(CRunningScript* script, int8_t* result) {
    if (script != nullptr) {
        script->ShutdownThisScript();
    }
    if (result != nullptr) {
        *result = 1;
    }
}

bool ReadUnsignedParameter(
    LegacyNativeOpcodeDispatchContext* context,
    CRunningScript* script,
    uint32_t* value) {
    if (context == nullptr || script == nullptr || value == nullptr ||
        context->host_api.read_param == nullptr) {
        return false;
    }
    const cleo_arm64_data_v1* parameter =
        context->host_api.read_param(context->host_api.context, script);
    if (parameter == nullptr) return false;
    *value = parameter->u;
    return true;
}

cleo_arm64_data_v1* GetScriptVariableDestination(
    LegacyNativeOpcodeDispatchContext* context,
    CRunningScript* script) {
    if (context == nullptr || script == nullptr ||
        context->host_api.get_script_variable == nullptr) {
        return nullptr;
    }
    return context->host_api.get_script_variable(
        context->host_api.context, script);
}

uint32_t* GetRegisterContext(
    LegacyNativeOpcodeDispatchContext* context,
    CRunningScript* script) {
    if (context == nullptr || context->script_loader == nullptr) {
        return nullptr;
    }
    return context->script_loader->FindRegisterContext(script);
}

bool HandleContextCall(
    LegacyNativeOpcodeDispatchContext* context,
    CRunningScript* script,
    int8_t* command_result) {
    uint32_t* registers = GetRegisterContext(context, script);
    uint32_t function_token = 0U;
    if (registers == nullptr ||
        !ReadUnsignedParameter(context, script, &function_token)) {
        TerminateMalformedScript(script, command_result);
        return true;
    }

    // The legacy adapter preserves integer context and writes the result to
    // context word zero, matching the original 0DD2 trampoline contract.
    if (function_token <= static_cast<uint32_t>(INT32_MAX)) {
        Opcode0DD2_inject(registers, static_cast<int32_t>(function_token));
    } else {
        registers[0] = 0U;
    }
    *command_result = 0;
    return true;
}

bool HandleContextSetRegister(
    LegacyNativeOpcodeDispatchContext* context,
    CRunningScript* script,
    int8_t* command_result) {
    uint32_t* registers = GetRegisterContext(context, script);
    uint32_t register_index = 0U;
    uint32_t value = 0U;
    if (registers == nullptr ||
        !ReadUnsignedParameter(context, script, &register_index) ||
        !ReadUnsignedParameter(context, script, &value) ||
        register_index >= kLegacyCallContextWordCount) {
        TerminateMalformedScript(script, command_result);
        return true;
    }

    registers[register_index] = value;
    *command_result = 0;
    return true;
}

bool HandleContextGetRegister(
    LegacyNativeOpcodeDispatchContext* context,
    CRunningScript* script,
    int8_t* command_result) {
    uint32_t* registers = GetRegisterContext(context, script);
    cleo_arm64_data_v1* destination =
        GetScriptVariableDestination(context, script);
    uint32_t register_index = 0U;
    if (registers == nullptr || destination == nullptr ||
        !ReadUnsignedParameter(context, script, &register_index) ||
        register_index >= kLegacyCallContextWordCount) {
        TerminateMalformedScript(script, command_result);
        return true;
    }

    destination->u = registers[register_index];
    *command_result = 0;
    return true;
}

bool HandlePlatformOrGameVersion(
    LegacyNativeOpcodeDispatchContext* context,
    CRunningScript* script,
    uint16_t opcode,
    int8_t* command_result) {
    cleo_arm64_data_v1* destination =
        GetScriptVariableDestination(context, script);
    if (destination == nullptr || command_result == nullptr) {
        TerminateMalformedScript(script, command_result);
        return true;
    }

    destination->u = opcode == kGetPlatformOpcode
        ? 1U
        : kGtasa200OrHigherGameVersion;
    *command_result = 0;
    return true;
}

bool HandleGetLabelAddress(
    LegacyNativeOpcodeDispatchContext* context,
    CRunningScript* script,
    int8_t* command_result) {
    if (context == nullptr || context->script_loader == nullptr ||
        script == nullptr) {
        TerminateMalformedScript(script, command_result);
        return true;
    }

    // This module owns only scripts loaded from its external .csa directory.
    // Let the original game/CLEO dispatcher handle every other script.
    if (!context->script_loader->OwnsScript(script)) return false;

    // Keep the original 0AC6 read order in a helper with a host regression test.
    uint32_t raw_offset = 0U;
    cleo_arm64_data_v1* destination = nullptr;
    if (!ReadGetLabelPointerOperands(
            [&](uint32_t* value) {
                return ReadUnsignedParameter(context, script, value);
            },
            [&]() {
                return GetScriptVariableDestination(context, script);
            },
            &raw_offset, &destination)) {
        TerminateMalformedScript(script, command_result);
        return true;
    }

    int32_t signed_offset = 0;
    std::memcpy(&signed_offset, &raw_offset, sizeof(signed_offset));
    uint32_t scm_address = 0U;
    if (!context->script_loader->EncodeScriptOffset(
            script, signed_offset, &scm_address)) {
        // An offset outside this script's registered bytecode is invalid.
        TerminateMalformedScript(script, command_result);
        return true;
    }

    destination->u = scm_address;
    *command_result = 0;
    return true;
}

bool HandleGetFunctionAddress(
    LegacyNativeOpcodeDispatchContext* context,
    CRunningScript* script,
    int8_t* command_result) {
    if (context == nullptr || context->backend == nullptr ||
        script == nullptr || command_result == nullptr) {
        TerminateMalformedScript(script, command_result);
        return true;
    }

    scm_vm::ScmBytecodeView view;
    if (ResolveScriptBytecodeView(script, &view) !=
        scm_vm::ScmBytecodeViewStatus::kOk ||
        view.instruction_pointer >= view.size) {
        TerminateMalformedScript(script, command_result);
        return true;
    }

    // The hook has already stepped over the opcode word, so the IP is at the
    // first operand. Decode both operands transactionally before touching the
    // live cursor.
    scm_vm::BytecodeCursor cursor(
        view.begin, view.size,
        static_cast<std::size_t>(view.instruction_pointer));
    scm_vm::ScmParameterOperand destination_operand;
    scm_vm::ScmParameterOperand name_operand;
    if (scm_vm::ReadScmParameterOperand(
            &cursor, &destination_operand, false) !=
            scm_vm::ScmParameterDecodeStatus::kOk ||
        scm_vm::ReadScmParameterOperand(
            &cursor, &name_operand, false) !=
            scm_vm::ScmParameterDecodeStatus::kOk ||
        !IsNumberVariableDestination(destination_operand.type)) {
        TerminateMalformedScript(script, command_result);
        return true;
    }

    // Resolve the writable SCM destination through the pinned PSDK method.
    script->m_pCurrentIP = const_cast<unsigned char*>(
        view.begin + destination_operand.bytecode_begin);
    tScriptParam* destination = script->GetPointerToScriptVariable(0);
    if (destination == nullptr ||
        script->m_pCurrentIP !=
            view.begin + destination_operand.bytecode_end) {
        TerminateMalformedScript(script, command_result);
        return true;
    }

    destination->uParam = 0U;
    script->m_pCurrentIP = const_cast<unsigned char*>(
        view.begin + cursor.position());

    char symbol_name[256] = {};
    const bool copied_symbol = CopySymbolName(
        name_operand, symbol_name, sizeof(symbol_name));
    script->m_pCurrentIP = const_cast<unsigned char*>(
        view.begin + cursor.position());

    if (copied_symbol) {
        void* library = context->backend->get_library_handle("libGTASA.so");
        const uintptr_t address =
            context->backend->get_symbol(library, symbol_name);
        if (library != nullptr && address != 0U) {
            int32_t token = 0;
            if (abi::StoreScmNativeHandle(
                    abi::NativeHandleKind::kFunction,
                    reinterpret_cast<void*>(address),
                    token, library)) {
                destination->uParam = static_cast<uint32_t>(token);
            }
        }
    }

    *command_result = 0;
    return true;
}

bool HandleCallFunction(
    LegacyNativeOpcodeDispatchContext* context,
    CRunningScript* script,
    int8_t* command_result) {
    if (context == nullptr || script == nullptr ||
        command_result == nullptr) {
        TerminateMalformedScript(script, command_result);
        return true;
    }

    scm_vm::ScmBytecodeView view;
    if (ResolveScriptBytecodeView(script, &view) !=
        scm_vm::ScmBytecodeViewStatus::kOk ||
        view.instruction_pointer >= view.size) {
        TerminateMalformedScript(script, command_result);
        return true;
    }

    uint32_t instruction_pointer = view.instruction_pointer;
    ScriptCursorContext cursor_context;
    scm_vm::NativeCallHostCursorAccess cursor_access = {};
    InitializeScriptCursorAccess(view, &cursor_context, &cursor_access);

    const scm_vm::NativeCallScriptExecutionStatus status =
        scm_vm::ExecuteLegacyNativeCallOpcodeFromHostScript(
            view.begin, view.size, &instruction_pointer,
            &context->host_api, script, nullptr, nullptr, &cursor_access);

    switch (status) {
        case scm_vm::NativeCallScriptExecutionStatus::kOk:
        case scm_vm::NativeCallScriptExecutionStatus::kInvalidFunction:
        case scm_vm::NativeCallScriptExecutionStatus::kMarshalFailed:
        case scm_vm::NativeCallScriptExecutionStatus::kInvalidPlan:
        case scm_vm::NativeCallScriptExecutionStatus::kNativeCallFailed:
        case scm_vm::NativeCallScriptExecutionStatus::kResultWritebackFailed:
            // These statuses occur after the complete token and parameter
            // stream has been consumed; the next SCM command remains aligned.
            *command_result = 0;
            return true;
        case scm_vm::NativeCallScriptExecutionStatus::kInvalidInput:
        case scm_vm::NativeCallScriptExecutionStatus::kReadFailed:
        case scm_vm::NativeCallScriptExecutionStatus::kMalformedTokenStream:
        case scm_vm::NativeCallScriptExecutionStatus::kNullPointer:
        case scm_vm::NativeCallScriptExecutionStatus::kCursorSyncFailed:
        default:
            // A partial parameter read cannot be safely resynchronized.
            TerminateMalformedScript(script, command_result);
            return true;
    }
}


void LogUtilityProblem(const char* problem, uint16_t opcode) noexcept {
    static std::atomic<uint32_t> count{0U};
    const uint32_t current = count.fetch_add(1U);
    if (current < 32U) {
        __android_log_print(ANDROID_LOG_WARN, "CLEOMod64",
            "opcode %04X: %s%s", opcode, problem,
            current == 31U ? " (further messages suppressed)" : "");
    }
}

bool FinishUtilityOpcode(CRunningScript* script, uint16_t opcode,
                         scm_vm::UtilityOpcodeStatus status, int8_t* result) {
    if (result == nullptr) {
        TerminateMalformedScript(script, nullptr);
        return true;
    }
    switch (status) {
        case scm_vm::UtilityOpcodeStatus::kOk:
            *result = 0;
            return true;
        case scm_vm::UtilityOpcodeStatus::kRejected:
            LogUtilityProblem("request rejected", opcode);
            *result = 0;
            return true;
        case scm_vm::UtilityOpcodeStatus::kUnsupported:
            LogUtilityProblem("not supported on ARM64; script terminated", opcode);
            break;
        case scm_vm::UtilityOpcodeStatus::kOperandReadFailed:
        default:
            LogUtilityProblem("operands unreadable; script terminated", opcode);
            break;
    }
    TerminateMalformedScript(script, result);
    return true;
}

}  // namespace

bool InitializeLegacyNativeOpcodeDispatchContext(
    const Aml64HookBackend* backend,
    Gtasa210CleoScriptLoader* script_loader,
    LegacyNativeOpcodeDispatchContext* context) noexcept {
    if (backend == nullptr || context == nullptr || !backend->available()) {
        return false;
    }

    context->backend = backend;
    context->script_loader = script_loader;
    context->host_api = {};
    context->host_api.struct_size = sizeof(context->host_api);
    context->host_api.abi_version = CLEO_ARM64_RUNTIME_ABI_V1;
    context->host_api.read_param = &ReadParam;
    context->host_api.get_script_variable = &GetScriptVariable;
    context->host_api.call_native = &cleomod_arm64_host_call_native_aapcs64;
    context->memory_access = scm_vm::MakeVirtualAddressMemoryAccess(
        &::cleomod::abi::VirtualAddresses());
    return true;
}

bool HandleLegacyNativeOpcode(
    void* opaque_context,
    CRunningScript* script,
    uint16_t opcode,
    int8_t* command_result) noexcept {
    if (!IsHandledOpcode(opcode)) {
        return false;
    }

    auto* context =
        static_cast<LegacyNativeOpcodeDispatchContext*>(opaque_context);
    if (context == nullptr || context->script_loader == nullptr ||
        script == nullptr) {
        // This adapter has no safe state for scripts outside its own loader.
        return false;
    }
    if (!context->script_loader->OwnsScript(script)) {
        // Preserve the original game/CLEO dispatcher for every unmanaged script.
        return false;
    }

    try {
        switch (opcode) {
            case kGetLabelAddressOpcode:
                return HandleGetLabelAddress(context, script, command_result);
            case kGetFunctionAddressOpcode:
                return HandleGetFunctionAddress(
                    context, script, command_result);
            case kContextCallOpcode:
                return HandleContextCall(context, script, command_result);
            case kContextSetRegisterOpcode:
                return HandleContextSetRegister(
                    context, script, command_result);
            case kContextGetRegisterOpcode:
                return HandleContextGetRegister(
                    context, script, command_result);
            case kGetPlatformOpcode:
            case kGetGameVersionOpcode:
                return HandlePlatformOrGameVersion(
                    context, script, opcode, command_result);
            case kLegacyCallFunctionOpcode:
                return HandleCallFunction(context, script, command_result);
            case kGetImageBaseOpcode:
            case kSearchMemoryOpcode:
                return FinishUtilityOpcode(script, opcode,
                    scm_vm::ExecuteUnsupportedImageOpcode(), command_result);
            case kReadMemoryOpcode:
                return FinishUtilityOpcode(script, opcode,
                    scm_vm::ExecuteReadMemory(&context->host_api, script,
                                              context->memory_access), command_result);
            case kWriteMemoryOpcode:
                return FinishUtilityOpcode(script, opcode,
                    scm_vm::ExecuteWriteMemory(&context->host_api, script,
                                               context->memory_access), command_result);
            case kGetGameVersionExOpcode:
                return FinishUtilityOpcode(script, opcode,
                    scm_vm::ExecuteGetGameVersionEx(&context->host_api, script,
                                                    context->game_version), command_result);
            case kSetMutexVarOpcode:
                return FinishUtilityOpcode(script, opcode,
                    scm_vm::ExecuteSetMutexVar(&context->host_api, script,
                        &scm_vm::ProcessMutexVariables()), command_result);
            case kGetMutexVarOpcode:
                return FinishUtilityOpcode(script, opcode,
                    scm_vm::ExecuteGetMutexVar(&context->host_api, script,
                        &scm_vm::ProcessMutexVariables()), command_result);
            default:
                return false;
        }
    } catch (...) {
        // Never allow C++ exceptions to unwind through the game hook boundary.
        TerminateMalformedScript(script, command_result);
        return true;
    }
}

}  // namespace gtasa210
}  // namespace arm64
}  // namespace cleomod
