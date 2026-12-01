#include "gtasa210_legacy_native_opcode_dispatcher.h"

#include "gtasa210_process_one_command_hook.h"
#include "aapcs64_argument_marshalling.h"

#include "../cleo_vm/bytecode_cursor.h"
#include "../cleo_vm/native_call_host_adapter.h"
#include "../cleo_vm/native_call_script_execution.h"
#include "../cleo_vm/scm_parameter_decoder.h"
#include "../scm_native_handle_registry.h"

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

bool IsStringVariable(scm_vm::ScmParameterType type) {
    return type == scm_vm::ScmParameterType::kGlobalShortStringVariable ||
           type == scm_vm::ScmParameterType::kLocalShortStringVariable ||
           type == scm_vm::ScmParameterType::kGlobalLongStringVariable ||
           type == scm_vm::ScmParameterType::kLocalLongStringVariable;
}

std::size_t StringVariableWidth(scm_vm::ScmParameterType type) {
    switch (type) {
        case scm_vm::ScmParameterType::kGlobalShortStringVariable:
        case scm_vm::ScmParameterType::kLocalShortStringVariable:
            return 8U;
        case scm_vm::ScmParameterType::kGlobalLongStringVariable:
        case scm_vm::ScmParameterType::kLocalLongStringVariable:
            return 16U;
        default:
            return 0U;
    }
}

bool CopySymbolName(
    CRunningScript* script,
    const scm_vm::ScmBytecodeView& view,
    const scm_vm::ScmParameterOperand& operand,
    char* output,
    std::size_t output_capacity) {
    if (script == nullptr || output == nullptr || output_capacity < 2U) {
        return false;
    }

    const uint8_t* source = nullptr;
    std::size_t source_size = 0U;
    uint8_t variable_bytes[16] = {};

    switch (operand.type) {
        case scm_vm::ScmParameterType::kStaticShortString:
        case scm_vm::ScmParameterType::kStaticLongString:
        case scm_vm::ScmParameterType::kStaticPascalString:
            source = operand.literal_bytes.data();
            source_size = operand.literal_bytes.size();
            break;
        default:
            if (!IsStringVariable(operand.type)) {
                return false;
            }
            source_size = StringVariableWidth(operand.type);
            if (source_size == 0U) return false;
            script->m_pCurrentIP = const_cast<unsigned char*>(
                view.begin + operand.bytecode_begin);
            tScriptParam* variable = script->GetPointerToScriptVariable(0);
            if (variable == nullptr ||
                script->m_pCurrentIP != view.begin + operand.bytecode_end) {
                return false;
            }
            std::memcpy(variable_bytes, variable, source_size);
            source = variable_bytes;
            break;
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
        view.instruction_pointer > view.size ||
        view.size - view.instruction_pointer < 2U) {
        TerminateMalformedScript(script, command_result);
        return true;
    }

    // Decode both operands transactionally before touching the live cursor.
    scm_vm::BytecodeCursor cursor(
        view.begin, view.size,
        static_cast<std::size_t>(view.instruction_pointer) + 2U);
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
        script, view, name_operand, symbol_name, sizeof(symbol_name));
    // Restore the cursor even if a string-variable lookup failed midway.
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
        view.instruction_pointer > view.size ||
        view.size - view.instruction_pointer < 2U) {
        TerminateMalformedScript(script, command_result);
        return true;
    }

    uint32_t instruction_pointer = view.instruction_pointer + 2U;
    ScriptCursorContext cursor_context;
    scm_vm::NativeCallHostCursorAccess cursor_access = {};
    view.instruction_pointer = instruction_pointer;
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

}  // namespace

bool InitializeLegacyNativeOpcodeDispatchContext(
    const Aml64HookBackend* backend,
    LegacyNativeOpcodeDispatchContext* context) noexcept {
    if (backend == nullptr || context == nullptr || !backend->available()) {
        return false;
    }

    context->backend = backend;
    context->host_api = {};
    context->host_api.struct_size = sizeof(context->host_api);
    context->host_api.abi_version = CLEO_ARM64_RUNTIME_ABI_V1;
    context->host_api.read_param = &ReadParam;
    context->host_api.get_script_variable = &GetScriptVariable;
    context->host_api.call_native = &cleomod_arm64_host_call_native_aapcs64;
    return true;
}

bool HandleLegacyNativeOpcode(
    void* opaque_context,
    CRunningScript* script,
    uint16_t opcode,
    int8_t* command_result) noexcept {
    if (opcode != kGetFunctionAddressOpcode &&
        opcode != kLegacyCallFunctionOpcode) {
        return false;
    }

    auto* context =
        static_cast<LegacyNativeOpcodeDispatchContext*>(opaque_context);
    try {
        if (opcode == kGetFunctionAddressOpcode) {
            return HandleGetFunctionAddress(context, script, command_result);
        }
        return HandleCallFunction(context, script, command_result);
    } catch (...) {
        // Never allow C++ exceptions to unwind through the game hook boundary.
        TerminateMalformedScript(script, command_result);
        return true;
    }
}

}  // namespace gtasa210
}  // namespace arm64
}  // namespace cleomod
