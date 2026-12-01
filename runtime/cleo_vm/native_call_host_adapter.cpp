#include "native_call_host_adapter.h"
#include "native_call_signature.h"

#include <cstring>

#include "../../runtime/scm_native_handle_registry.h"

namespace cleomod {
namespace scm_vm {
namespace {

bool IsCursorAccessValid(const NativeCallHostCursorAccess* access) {
    return access == nullptr ||
        (access->read_instruction_pointer != nullptr &&
         access->write_instruction_pointer != nullptr);
}

int32_t CommitHostInstructionPointer(void* context, uint32_t offset) {
    if (context == nullptr) return 1;
    auto* script = static_cast<NativeCallHostScriptContext*>(context);
    if (script->instruction_pointer == nullptr ||
        script->cursor_access == nullptr ||
        script->cursor_access->write_instruction_pointer == nullptr) {
        return 1;
    }
    *script->instruction_pointer = offset;
    return script->cursor_access->write_instruction_pointer(
        script->cursor_access->context, script->script_handle, offset);
}

int32_t SyncHostInstructionPointerFromScript(
    NativeCallHostScriptContext* script) {
    if (script == nullptr || script->cursor_access == nullptr) return 0;
    if (script->instruction_pointer == nullptr ||
        script->cursor_access->read_instruction_pointer == nullptr) {
        return 1;
    }
    return script->cursor_access->read_instruction_pointer(
        script->cursor_access->context, script->script_handle,
        script->instruction_pointer);
}

NativeCallScriptExecutionStatus ConsumeNativeCallArgumentsWithoutCalling(
    const uint8_t* bytecode,
    std::size_t bytecode_size,
    uint32_t* instruction_pointer,
    const cleo_arm64_host_api_v1* host_api,
    void* script_handle,
    const NativeCallHostCursorAccess* cursor_access) {
    if (bytecode == nullptr || instruction_pointer == nullptr ||
        host_api == nullptr || script_handle == nullptr ||
        !IsCursorAccessValid(cursor_access)) {
        return NativeCallScriptExecutionStatus::kInvalidInput;
    }

    const SignatureDecodeResult decoded = DecodeLegacyNativeCallSignature(
        bytecode, bytecode_size, static_cast<std::size_t>(*instruction_pointer));
    if (decoded.status != SignatureDecodeStatus::kOk ||
        decoded.next_offset > UINT32_MAX) {
        return NativeCallScriptExecutionStatus::kMalformedTokenStream;
    }

    NativeCallHostScriptContext context = {};
    context.host_api = host_api;
    context.script_handle = script_handle;
    context.instruction_pointer = instruction_pointer;
    context.cursor_access = cursor_access;

    // Consume the complete token list before consuming its typed parameters.
    *instruction_pointer = static_cast<uint32_t>(decoded.next_offset);
    if (cursor_access != nullptr &&
        cursor_access->write_instruction_pointer(
            cursor_access->context, script_handle, *instruction_pointer) != 0) {
        return NativeCallScriptExecutionStatus::kCursorSyncFailed;
    }

    for (const NativeCallTokenKind token : decoded.signature.tokens) {
        NativeCallReadKind read_kind;
        switch (token) {
            case NativeCallTokenKind::kI32:
                read_kind = NativeCallReadKind::kI32;
                break;
            case NativeCallTokenKind::kF32:
                read_kind = NativeCallReadKind::kF32;
                break;
            case NativeCallTokenKind::kPointer:
                read_kind = NativeCallReadKind::kPointer;
                break;
            case NativeCallTokenKind::kResultI32:
                read_kind = NativeCallReadKind::kResultI32;
                break;
            case NativeCallTokenKind::kResultF32:
                read_kind = NativeCallReadKind::kResultF32;
                break;
            default:
                return NativeCallScriptExecutionStatus::kMalformedTokenStream;
        }

        uint64_t ignored_value = 0U;
        if (ReadNativeCallTokenFromHostApi(
                &context, read_kind, &ignored_value) != 0) {
            return NativeCallScriptExecutionStatus::kReadFailed;
        }
    }

    return NativeCallScriptExecutionStatus::kInvalidFunction;
}

}  // namespace

int32_t ReadNativeCallTokenFromHostApi(
    void* context, NativeCallReadKind kind, uint64_t* value) {
    if (context == nullptr || value == nullptr) return 1;
    auto* script = static_cast<NativeCallHostScriptContext*>(context);
    if (script->host_api == nullptr || script->script_handle == nullptr) {
        return 1;
    }

    switch (kind) {
        case NativeCallReadKind::kI32:
        case NativeCallReadKind::kF32: {
            if (script->host_api->read_param == nullptr) return 1;
            cleo_arm64_data_v1* parameter = script->host_api->read_param(
                script->host_api->context, script->script_handle);
            if (parameter == nullptr) return 1;
            const uint64_t parameter_value =
                static_cast<uint64_t>(parameter->u);
            if (SyncHostInstructionPointerFromScript(script) != 0) return 1;
            *value = parameter_value;
            return 0;
        }
        case NativeCallReadKind::kPointer:
        case NativeCallReadKind::kResultI32:
        case NativeCallReadKind::kResultF32: {
            if (script->host_api->get_script_variable == nullptr) return 1;
            cleo_arm64_data_v1* variable =
                script->host_api->get_script_variable(
                    script->host_api->context, script->script_handle);
            if (variable == nullptr) return 1;
            const uintptr_t native_pointer =
                reinterpret_cast<uintptr_t>(variable);
            if (SyncHostInstructionPointerFromScript(script) != 0) return 1;
            *value = static_cast<uint64_t>(native_pointer);
            if (kind == NativeCallReadKind::kResultI32 ||
                kind == NativeCallReadKind::kResultF32) {
                script->pending_result_destination = native_pointer;
                script->pending_result_kind =
                    kind == NativeCallReadKind::kResultI32
                        ? CLEO_ARM64_ARGUMENT_I32 : CLEO_ARM64_ARGUMENT_F32;
            }
            return 0;
        }
        default:
            return 1;
    }
}



int32_t WriteNativeCallResultToHostApi(
    void* context,
    uintptr_t native_destination,
    uint32_t result_kind,
    const cleo_arm64_native_argument_value_v1* result_value) {
    if (context == nullptr || native_destination == 0U ||
        result_value == nullptr) return 1;
    auto* script = static_cast<NativeCallHostScriptContext*>(context);
    if (script->pending_result_destination != native_destination ||
        script->pending_result_kind != result_kind) return 1;

    uint32_t bits = 0U;
    if (result_kind == CLEO_ARM64_ARGUMENT_I32) {
        std::memcpy(&bits, &result_value->i32, sizeof(bits));
    } else if (result_kind == CLEO_ARM64_ARGUMENT_F32) {
        std::memcpy(&bits, &result_value->f32, sizeof(bits));
    } else {
        return 1;
    }

    // This pointer was obtained from the host's current script-variable API
    // and is consumed synchronously before the opcode handler returns.
    std::memcpy(reinterpret_cast<void*>(native_destination), &bits, sizeof(bits));
    script->pending_result_destination = 0U;
    script->pending_result_kind = 0U;
    return 0;
}

NativeCallScriptExecutionStatus ExecuteLegacyNativeCallOpcodeWithHostApi(
    const uint8_t* bytecode,
    std::size_t bytecode_size,
    uint32_t* instruction_pointer,
    const cleo_arm64_host_api_v1* host_api,
    void* script_handle,
    uintptr_t function_address,
    NativeResultWritebackCallback writeback,
    void* writeback_context,
    const NativeCallHostCursorAccess* cursor_access) {
    if (host_api == nullptr || script_handle == nullptr ||
        !IsCursorAccessValid(cursor_access) ||
        (cursor_access != nullptr && instruction_pointer == nullptr)) {
        return NativeCallScriptExecutionStatus::kInvalidInput;
    }
    NativeCallHostScriptContext context = {};
    context.host_api = host_api;
    context.script_handle = script_handle;
    context.instruction_pointer = instruction_pointer;
    context.cursor_access = cursor_access;
    if (writeback == nullptr) {
        writeback = &WriteNativeCallResultToHostApi;
        writeback_context = &context;
    }
    return ExecuteLegacyNativeCallOpcode(
        bytecode, bytecode_size, instruction_pointer,
        &ReadNativeCallTokenFromHostApi, &context,
        host_api, function_address, writeback, writeback_context,
        cursor_access == nullptr ? nullptr : &CommitHostInstructionPointer,
        cursor_access == nullptr ? nullptr : &context);
}


NativeCallScriptExecutionStatus ExecuteLegacyNativeCallOpcodeFromHostScript(
    const uint8_t* bytecode,
    std::size_t bytecode_size,
    uint32_t* instruction_pointer,
    const cleo_arm64_host_api_v1* host_api,
    void* script_handle,
    NativeResultWritebackCallback writeback,
    void* writeback_context,
    const NativeCallHostCursorAccess* cursor_access) {
    if (host_api == nullptr || script_handle == nullptr ||
        instruction_pointer == nullptr || host_api->read_param == nullptr ||
        !IsCursorAccessValid(cursor_access)) {
        return NativeCallScriptExecutionStatus::kInvalidInput;
    }

    // Legacy 0DDE begins with function-address/token and add-image-base params.
    if (cursor_access != nullptr &&
        cursor_access->write_instruction_pointer(
            cursor_access->context, script_handle, *instruction_pointer) != 0) {
        return NativeCallScriptExecutionStatus::kCursorSyncFailed;
    }
    cleo_arm64_data_v1* function_parameter =
        host_api->read_param(host_api->context, script_handle);
    if (function_parameter == nullptr) {
        return NativeCallScriptExecutionStatus::kReadFailed;
    }
    // read_param may reuse its backing ScriptParams slot on the next call.
    const uint32_t function_token = function_parameter->u;
    if (cursor_access != nullptr &&
        cursor_access->read_instruction_pointer(
            cursor_access->context, script_handle, instruction_pointer) != 0) {
        return NativeCallScriptExecutionStatus::kCursorSyncFailed;
    }

    cleo_arm64_data_v1* image_base_parameter =
        host_api->read_param(host_api->context, script_handle);
    if (image_base_parameter == nullptr) {
        return NativeCallScriptExecutionStatus::kReadFailed;
    }
    const uint32_t add_image_base = image_base_parameter->u;
    if (cursor_access != nullptr &&
        cursor_access->read_instruction_pointer(
            cursor_access->context, script_handle, instruction_pointer) != 0) {
        return NativeCallScriptExecutionStatus::kCursorSyncFailed;
    }

    void* function = nullptr;
    if (add_image_base == 0U && function_token != 0U &&
        function_token <= static_cast<uint32_t>(INT32_MAX)) {
        function = ::cleomod::abi::ResolveScmNativeHandle(
            ::cleomod::abi::NativeHandleKind::kFunction,
            static_cast<int32_t>(function_token));
    }

    if (function == nullptr) {
        // Even an invalid/stale function token must not leave its signature
        // and arguments to be reinterpreted as subsequent SCM opcodes.
        return ConsumeNativeCallArgumentsWithoutCalling(
            bytecode, bytecode_size, instruction_pointer,
            host_api, script_handle, cursor_access);
    }

    return ExecuteLegacyNativeCallOpcodeWithHostApi(
        bytecode, bytecode_size, instruction_pointer,
        host_api, script_handle, reinterpret_cast<uintptr_t>(function),
        writeback, writeback_context, cursor_access);
}

}  // namespace scm_vm
}  // namespace cleomod
