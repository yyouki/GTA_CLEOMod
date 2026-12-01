#include "../runtime/cleo_vm/native_call_host_adapter.h"
#include "../runtime/scm_native_handle_registry.h"

#include <cassert>
#include <cstdint>

namespace {

struct HostScriptFixture {
    void* expected_script = reinterpret_cast<void*>(static_cast<uintptr_t>(0x1234U));
    cleo_arm64_data_v1 parameters[4] = {};
    cleo_arm64_data_v1 variables[3] = {};
    uint32_t parameter_reads = 0U;
    uint32_t variable_reads = 0U;
    uint32_t native_calls = 0U;
    uint32_t* instruction_pointer = nullptr;
    uint32_t script_instruction_pointer = 0U;
    bool use_script_instruction_pointer = false;
    bool fail_cursor_read = false;
    bool fail_cursor_write = false;
    uint32_t variable_advance = 0U;
    uint32_t parameter_advance = 0U;
    uintptr_t expected_native_address = static_cast<uintptr_t>(0x7777U);
    bool fail_parameter = false;
    bool fail_variable = false;
    bool reuse_parameter_storage = false;
    cleo_arm64_data_v1 shared_parameter = {};
};

cleo_arm64_data_v1* ReadParam(void* context, void* script_handle) {
    auto* fixture = static_cast<HostScriptFixture*>(context);
    if (script_handle != fixture->expected_script || fixture->fail_parameter ||
        fixture->parameter_reads >= 4U) return nullptr;
    cleo_arm64_data_v1* parameter =
        &fixture->parameters[fixture->parameter_reads++];
    if (fixture->use_script_instruction_pointer) {
        fixture->script_instruction_pointer += fixture->parameter_advance;
    } else if (fixture->instruction_pointer != nullptr) {
        *fixture->instruction_pointer += fixture->parameter_advance;
    }
    if (fixture->reuse_parameter_storage) {
        fixture->shared_parameter = *parameter;
        return &fixture->shared_parameter;
    }
    return parameter;
}

cleo_arm64_data_v1* GetScriptVariable(void* context, void* script_handle) {
    auto* fixture = static_cast<HostScriptFixture*>(context);
    if (script_handle != fixture->expected_script || fixture->fail_variable ||
        fixture->variable_reads >= 3U) return nullptr;
    cleo_arm64_data_v1* variable =
        &fixture->variables[fixture->variable_reads++];
    if (fixture->use_script_instruction_pointer) {
        fixture->script_instruction_pointer += fixture->variable_advance;
    } else if (fixture->instruction_pointer != nullptr) {
        *fixture->instruction_pointer += fixture->variable_advance;
    }
    return variable;
}

void TestTokenKindsUseTheCorrectHostCallbacks() {
    HostScriptFixture fixture;
    fixture.parameters[0].u = 0xF1234567U;
    fixture.parameters[1].u = 0x3FC00000U;

    cleo_arm64_host_api_v1 api = {};
    api.context = &fixture;
    api.read_param = &ReadParam;
    api.get_script_variable = &GetScriptVariable;
    cleomod::scm_vm::NativeCallHostScriptContext context{
        &api, fixture.expected_script};

    uint64_t value = 0U;
    assert(cleomod::scm_vm::ReadNativeCallTokenFromHostApi(
        &context, cleomod::scm_vm::NativeCallReadKind::kI32, &value) == 0);
    assert(value == 0xF1234567U);
    assert(cleomod::scm_vm::ReadNativeCallTokenFromHostApi(
        &context, cleomod::scm_vm::NativeCallReadKind::kF32, &value) == 0);
    assert(value == 0x3FC00000U);
    assert(fixture.parameter_reads == 2U);
    assert(fixture.variable_reads == 0U);

    assert(cleomod::scm_vm::ReadNativeCallTokenFromHostApi(
        &context, cleomod::scm_vm::NativeCallReadKind::kResultI32, &value) == 0);
    assert(value == reinterpret_cast<uintptr_t>(&fixture.variables[0]));
    assert(cleomod::scm_vm::ReadNativeCallTokenFromHostApi(
        &context, cleomod::scm_vm::NativeCallReadKind::kPointer, &value) == 0);
    assert(value == reinterpret_cast<uintptr_t>(&fixture.variables[1]));
    assert(cleomod::scm_vm::ReadNativeCallTokenFromHostApi(
        &context, cleomod::scm_vm::NativeCallReadKind::kResultF32, &value) == 0);
    assert(value == reinterpret_cast<uintptr_t>(&fixture.variables[2]));
    assert(fixture.variable_reads == 3U);
    assert(value > UINT32_MAX);
}


int32_t CallNativeNoResult(void* context, uintptr_t function_address,
                           const cleo_arm64_native_argument_v1* arguments,
                           uint32_t argument_count,
                           cleo_arm64_native_result_v1* result) {
    auto* fixture = static_cast<HostScriptFixture*>(context);
    if (function_address != fixture->expected_native_address ||
        arguments == nullptr || argument_count != 1U || result != nullptr ||
        arguments[0].kind != CLEO_ARM64_ARGUMENT_I32 ||
        arguments[0].value.i32 != 0x1234567) return 1;
    ++fixture->native_calls;
    return 0;
}


int32_t CallNativeF32(void* context, uintptr_t function_address,
                      const cleo_arm64_native_argument_v1* arguments,
                      uint32_t argument_count,
                      cleo_arm64_native_result_v1* result) {
    auto* fixture = static_cast<HostScriptFixture*>(context);
    if (function_address != fixture->expected_native_address ||
        arguments == nullptr || argument_count != 3U || result == nullptr ||
        result->kind != CLEO_ARM64_ARGUMENT_F32 ||
        arguments[0].kind != CLEO_ARM64_ARGUMENT_I32 ||
        arguments[0].value.i32 != 5 ||
        arguments[1].kind != CLEO_ARM64_ARGUMENT_F32 ||
        arguments[1].value.f32 != 1.5F ||
        arguments[2].kind != CLEO_ARM64_ARGUMENT_POINTER ||
        arguments[2].value.pointer !=
            reinterpret_cast<uintptr_t>(&fixture->variables[1])) return 1;
    ++fixture->native_calls;
    result->value.f32 = 17.25F;
    return 0;
}


int32_t CallNativeI32(void* context, uintptr_t function_address,
                      const cleo_arm64_native_argument_v1* arguments,
                      uint32_t argument_count,
                      cleo_arm64_native_result_v1* result) {
    auto* fixture = static_cast<HostScriptFixture*>(context);
    if (function_address != fixture->expected_native_address ||
        arguments == nullptr || argument_count != 1U || result == nullptr ||
        result->kind != CLEO_ARM64_ARGUMENT_I32 ||
        arguments[0].kind != CLEO_ARM64_ARGUMENT_I32 ||
        arguments[0].value.i32 != 9) return 1;
    ++fixture->native_calls;
    result->value.i32 = 0x76543210;
    return 0;
}

int32_t CallNativeI32Failure(void* context, uintptr_t function_address,
                             const cleo_arm64_native_argument_v1* arguments,
                             uint32_t argument_count,
                             cleo_arm64_native_result_v1* result) {
    auto* fixture = static_cast<HostScriptFixture*>(context);
    if (function_address != fixture->expected_native_address ||
        arguments == nullptr || argument_count != 1U || result == nullptr ||
        result->kind != CLEO_ARM64_ARGUMENT_I32 ||
        arguments[0].kind != CLEO_ARM64_ARGUMENT_I32 ||
        arguments[0].value.i32 != 9) return 2;
    ++fixture->native_calls;
    return 1;  // Deliberately fail before producing a result.
}

void TestBytecodeOpcodeCanUseHostApiDirectly() {
    HostScriptFixture fixture;
    fixture.parameters[0].i = 0x01234567;
    cleo_arm64_host_api_v1 api = {};
    api.context = &fixture;
    api.read_param = &ReadParam;
    api.get_script_variable = &GetScriptVariable;
    api.call_native = &CallNativeNoResult;

    const uint8_t bytecode[] = {
        'i', 0U, 0U, 0U, 0U, 0U, 0U, 0U,
        0U};
    uint32_t instruction_pointer = 0U;
    assert(cleomod::scm_vm::ExecuteLegacyNativeCallOpcodeWithHostApi(
        bytecode, sizeof(bytecode), &instruction_pointer,
        &api, fixture.expected_script, static_cast<uintptr_t>(0x7777U),
        nullptr, nullptr) == cleomod::scm_vm::NativeCallScriptExecutionStatus::kOk);
    assert(instruction_pointer == sizeof(bytecode));
    assert(fixture.parameter_reads == 1U);
    assert(fixture.variable_reads == 0U);
    assert(fixture.native_calls == 1U);
}


void TestFullOpcodeConsumesFunctionTokenAndRejectsImageBaseMode() {
    HostScriptFixture fixture;
    constexpr uintptr_t kNativeFunction =
        static_cast<uintptr_t>(0x1234567887654321ULL);
    int32_t function_token = 0;
    assert(cleomod::abi::NativeHandles().Insert(
        cleomod::abi::NativeHandleKind::kFunction,
        kNativeFunction, function_token));
    fixture.expected_native_address = kNativeFunction;
    fixture.parameters[0].u = static_cast<uint32_t>(function_token);
    fixture.parameters[1].u = 0U;  // No legacy image-base adjustment.
    fixture.parameters[2].i = 0x01234567;

    uint32_t instruction_pointer = 0U;
    fixture.instruction_pointer = &instruction_pointer;
    fixture.parameter_advance = 4U;
    cleo_arm64_host_api_v1 api = {};
    api.context = &fixture;
    api.read_param = &ReadParam;
    api.get_script_variable = &GetScriptVariable;
    api.call_native = &CallNativeNoResult;

    uint8_t bytecode[21] = {};
    bytecode[8] = static_cast<uint8_t>('i');
    const auto status = cleomod::scm_vm::ExecuteLegacyNativeCallOpcodeFromHostScript(
        bytecode, sizeof(bytecode), &instruction_pointer,
        &api, fixture.expected_script, nullptr, nullptr);
    assert(status == cleomod::scm_vm::NativeCallScriptExecutionStatus::kOk);
    assert(fixture.parameter_reads == 3U);
    assert(instruction_pointer == sizeof(bytecode));
    assert(fixture.native_calls == 1U);

    assert(cleomod::abi::NativeHandles().Erase(
        function_token, cleomod::abi::NativeHandleKind::kFunction));

    // Non-zero add-image-base is not interpreted as a truncated native address.
    fixture.parameter_reads = 0U;
    fixture.native_calls = 0U;
    instruction_pointer = 0U;
    fixture.parameters[1].u = 1U;
    assert(cleomod::scm_vm::ExecuteLegacyNativeCallOpcodeFromHostScript(
        bytecode, sizeof(bytecode), &instruction_pointer,
        &api, fixture.expected_script, nullptr, nullptr) ==
        cleomod::scm_vm::NativeCallScriptExecutionStatus::kInvalidFunction);
    assert(fixture.native_calls == 0U);
}



void TestInvalidFunctionStillConsumesItsEncodedArguments() {
    HostScriptFixture fixture;
    fixture.parameters[0].u = 0U;  // Invalid typed function token.
    fixture.parameters[1].u = 0U;
    fixture.parameters[2].i = 0x12345678;

    uint32_t instruction_pointer = 0U;
    fixture.instruction_pointer = &instruction_pointer;
    fixture.parameter_advance = 4U;

    cleo_arm64_host_api_v1 api = {};
    api.context = &fixture;
    api.read_param = &ReadParam;
    api.get_script_variable = &GetScriptVariable;
    api.call_native = &CallNativeNoResult;

    uint8_t bytecode[21] = {};
    bytecode[8] = static_cast<uint8_t>('i');
    const auto status =
        cleomod::scm_vm::ExecuteLegacyNativeCallOpcodeFromHostScript(
            bytecode, sizeof(bytecode), &instruction_pointer,
            &api, fixture.expected_script, nullptr, nullptr);

    assert(status ==
        cleomod::scm_vm::NativeCallScriptExecutionStatus::kInvalidFunction);
    assert(fixture.parameter_reads == 3U);
    assert(fixture.native_calls == 0U);
    assert(instruction_pointer == sizeof(bytecode));
}

void TestFunctionOperandSurvivesReusedReadParamStorage() {
    HostScriptFixture fixture;
    constexpr uintptr_t kNativeFunction =
        static_cast<uintptr_t>(0x1234567887654321ULL);
    int32_t function_token = 0;
    assert(cleomod::abi::NativeHandles().Insert(
        cleomod::abi::NativeHandleKind::kFunction,
        kNativeFunction, function_token));
    fixture.expected_native_address = kNativeFunction;
    fixture.parameters[0].u = static_cast<uint32_t>(function_token);
    fixture.parameters[1].u = 0U;
    fixture.parameters[2].i = 0x01234567;
    fixture.reuse_parameter_storage = true;

    uint32_t instruction_pointer = 0U;
    fixture.instruction_pointer = &instruction_pointer;
    fixture.parameter_advance = 4U;
    cleo_arm64_host_api_v1 api = {};
    api.context = &fixture;
    api.read_param = &ReadParam;
    api.get_script_variable = &GetScriptVariable;
    api.call_native = &CallNativeNoResult;

    uint8_t bytecode[21] = {};
    bytecode[8] = static_cast<uint8_t>('i');
    const auto status =
        cleomod::scm_vm::ExecuteLegacyNativeCallOpcodeFromHostScript(
            bytecode, sizeof(bytecode), &instruction_pointer,
            &api, fixture.expected_script, nullptr, nullptr);
    assert(status == cleomod::scm_vm::NativeCallScriptExecutionStatus::kOk);
    assert(fixture.parameter_reads == 3U);
    assert(fixture.native_calls == 1U);

    assert(cleomod::abi::NativeHandles().Erase(
        function_token, cleomod::abi::NativeHandleKind::kFunction));
}

void TestHostOpcodeWritesTypedFloatResultToScriptVariable() {
    HostScriptFixture fixture;
    constexpr uintptr_t kNativeFunction =
        static_cast<uintptr_t>(0x1234567887654321ULL);
    int32_t function_token = 0;
    assert(cleomod::abi::NativeHandles().Insert(
        cleomod::abi::NativeHandleKind::kFunction,
        kNativeFunction, function_token));
    fixture.expected_native_address = kNativeFunction;
    fixture.parameters[0].u = static_cast<uint32_t>(function_token);
    fixture.parameters[1].u = 0U;
    fixture.parameters[2].i = 5;
    fixture.parameters[3].f = 1.5F;

    uint32_t instruction_pointer = 0U;
    fixture.instruction_pointer = &instruction_pointer;
    fixture.parameter_advance = 4U;
    fixture.variable_advance = 4U;
    cleo_arm64_host_api_v1 api = {};
    api.context = &fixture;
    api.read_param = &ReadParam;
    api.get_script_variable = &GetScriptVariable;
    api.call_native = &CallNativeF32;

    uint8_t bytecode[57] = {};
    bytecode[8] = static_cast<uint8_t>('i');
    bytecode[16] = static_cast<uint8_t>('r');
    bytecode[17] = static_cast<uint8_t>('e');
    bytecode[18] = static_cast<uint8_t>('s');
    bytecode[19] = static_cast<uint8_t>('f');
    bytecode[24] = static_cast<uint8_t>('f');
    bytecode[32] = static_cast<uint8_t>('r');
    bytecode[33] = static_cast<uint8_t>('e');
    bytecode[34] = static_cast<uint8_t>('f');

    const auto status =
        cleomod::scm_vm::ExecuteLegacyNativeCallOpcodeFromHostScript(
            bytecode, sizeof(bytecode), &instruction_pointer,
            &api, fixture.expected_script, nullptr, nullptr);
    assert(status == cleomod::scm_vm::NativeCallScriptExecutionStatus::kOk);
    assert(instruction_pointer == sizeof(bytecode));
    assert(fixture.parameter_reads == 4U);
    assert(fixture.variable_reads == 2U);
    assert(fixture.native_calls == 1U);
    assert(fixture.variables[0].f == 17.25F);

    assert(cleomod::abi::NativeHandles().Erase(
        function_token, cleomod::abi::NativeHandleKind::kFunction));
}


void TestHostOpcodeWritesI32AndSuppressesWritebackOnNativeFailure() {
    HostScriptFixture fixture;
    constexpr uintptr_t kNativeFunction =
        static_cast<uintptr_t>(0x1234567887654321ULL);
    int32_t function_token = 0;
    assert(cleomod::abi::NativeHandles().Insert(
        cleomod::abi::NativeHandleKind::kFunction,
        kNativeFunction, function_token));
    fixture.expected_native_address = kNativeFunction;
    fixture.parameters[0].u = static_cast<uint32_t>(function_token);
    fixture.parameters[1].u = 0U;
    fixture.parameters[2].i = 9;

    uint32_t instruction_pointer = 0U;
    fixture.instruction_pointer = &instruction_pointer;
    fixture.parameter_advance = 4U;
    fixture.variable_advance = 4U;
    cleo_arm64_host_api_v1 api = {};
    api.context = &fixture;
    api.read_param = &ReadParam;
    api.get_script_variable = &GetScriptVariable;
    api.call_native = &CallNativeI32;

    uint8_t bytecode[33] = {};
    bytecode[8] = static_cast<uint8_t>('i');
    bytecode[16] = static_cast<uint8_t>('r');
    bytecode[17] = static_cast<uint8_t>('e');
    bytecode[18] = static_cast<uint8_t>('s');
    bytecode[19] = static_cast<uint8_t>('i');
    fixture.variables[0].i = 101;
    assert(cleomod::scm_vm::ExecuteLegacyNativeCallOpcodeFromHostScript(
        bytecode, sizeof(bytecode), &instruction_pointer,
        &api, fixture.expected_script, nullptr, nullptr) ==
        cleomod::scm_vm::NativeCallScriptExecutionStatus::kOk);
    assert(fixture.variables[0].i == 0x76543210);
    assert(fixture.parameter_reads == 3U);
    assert(fixture.variable_reads == 1U);
    assert(fixture.native_calls == 1U);

    fixture.parameter_reads = 0U;
    fixture.variable_reads = 0U;
    fixture.native_calls = 0U;
    fixture.parameters[0].u = static_cast<uint32_t>(function_token);
    fixture.parameters[1].u = 0U;
    fixture.parameters[2].i = 9;
    fixture.variables[0].i = 101;
    instruction_pointer = 0U;
    api.call_native = &CallNativeI32Failure;
    assert(cleomod::scm_vm::ExecuteLegacyNativeCallOpcodeFromHostScript(
        bytecode, sizeof(bytecode), &instruction_pointer,
        &api, fixture.expected_script, nullptr, nullptr) ==
        cleomod::scm_vm::NativeCallScriptExecutionStatus::kNativeCallFailed);
    assert(fixture.variables[0].i == 101);
    assert(fixture.native_calls == 1U);

    assert(cleomod::abi::NativeHandles().Erase(
        function_token, cleomod::abi::NativeHandleKind::kFunction));
}


int32_t ReadHostScriptInstructionPointer(
    void* context, void* script_handle, uint32_t* instruction_pointer) {
    auto* fixture = static_cast<HostScriptFixture*>(context);
    if (script_handle != fixture->expected_script ||
        instruction_pointer == nullptr || fixture->fail_cursor_read) {
        return 1;
    }
    *instruction_pointer = fixture->script_instruction_pointer;
    return 0;
}

int32_t WriteHostScriptInstructionPointer(
    void* context, void* script_handle, uint32_t instruction_pointer) {
    auto* fixture = static_cast<HostScriptFixture*>(context);
    if (script_handle != fixture->expected_script ||
        fixture->fail_cursor_write) {
        return 1;
    }
    fixture->script_instruction_pointer = instruction_pointer;
    return 0;
}

void TestHostAdapterSynchronizesNativeScriptCursor() {
    HostScriptFixture fixture;
    constexpr uintptr_t kNativeFunction =
        static_cast<uintptr_t>(0x1234567887654321ULL);
    int32_t function_token = 0;
    assert(cleomod::abi::NativeHandles().Insert(
        cleomod::abi::NativeHandleKind::kFunction,
        kNativeFunction, function_token));

    fixture.expected_native_address = kNativeFunction;
    fixture.parameters[0].u = static_cast<uint32_t>(function_token);
    fixture.parameters[1].u = 0U;
    fixture.parameters[2].i = 9;
    fixture.use_script_instruction_pointer = true;
    fixture.parameter_advance = 4U;
    fixture.variable_advance = 4U;

    cleo_arm64_host_api_v1 api = {};
    api.context = &fixture;
    api.read_param = &ReadParam;
    api.get_script_variable = &GetScriptVariable;
    api.call_native = &CallNativeI32;

    const cleomod::scm_vm::NativeCallHostCursorAccess cursor_access = {
        &ReadHostScriptInstructionPointer,
        &WriteHostScriptInstructionPointer,
        &fixture
    };

    uint8_t bytecode[33] = {};
    bytecode[8] = static_cast<uint8_t>('i');
    bytecode[16] = static_cast<uint8_t>('r');
    bytecode[17] = static_cast<uint8_t>('e');
    bytecode[18] = static_cast<uint8_t>('s');
    bytecode[19] = static_cast<uint8_t>('i');

    uint32_t instruction_pointer = 0U;
    fixture.variables[0].i = 101;
    assert(cleomod::scm_vm::ExecuteLegacyNativeCallOpcodeFromHostScript(
        bytecode, sizeof(bytecode), &instruction_pointer,
        &api, fixture.expected_script, nullptr, nullptr, &cursor_access) ==
        cleomod::scm_vm::NativeCallScriptExecutionStatus::kOk);

    assert(fixture.script_instruction_pointer == sizeof(bytecode));
    assert(instruction_pointer == sizeof(bytecode));
    assert(fixture.variables[0].i == 0x76543210);
    assert(fixture.parameter_reads == 3U);
    assert(fixture.variable_reads == 1U);
    assert(fixture.native_calls == 1U);

    fixture.parameter_reads = 0U;
    fixture.variable_reads = 0U;
    fixture.native_calls = 0U;
    fixture.script_instruction_pointer = 0U;
    instruction_pointer = 0U;
    fixture.fail_cursor_write = true;
    assert(cleomod::scm_vm::ExecuteLegacyNativeCallOpcodeFromHostScript(
        bytecode, sizeof(bytecode), &instruction_pointer,
        &api, fixture.expected_script, nullptr, nullptr, &cursor_access) ==
        cleomod::scm_vm::NativeCallScriptExecutionStatus::kCursorSyncFailed);
    assert(fixture.native_calls == 0U);

    assert(cleomod::abi::NativeHandles().Erase(
        function_token, cleomod::abi::NativeHandleKind::kFunction));
}

void TestRejectsNullAndUnavailableHostCallbacks() {
    uint64_t value = 0U;
    HostScriptFixture fixture;
    cleo_arm64_host_api_v1 api = {};
    api.context = &fixture;
    cleomod::scm_vm::NativeCallHostScriptContext context{
        &api, fixture.expected_script};

    assert(cleomod::scm_vm::ReadNativeCallTokenFromHostApi(
        nullptr, cleomod::scm_vm::NativeCallReadKind::kI32, &value) != 0);
    assert(cleomod::scm_vm::ReadNativeCallTokenFromHostApi(
        &context, cleomod::scm_vm::NativeCallReadKind::kI32, &value) != 0);
    assert(cleomod::scm_vm::ReadNativeCallTokenFromHostApi(
        &context, cleomod::scm_vm::NativeCallReadKind::kPointer, &value) != 0);

    api.read_param = &ReadParam;
    api.get_script_variable = &GetScriptVariable;
    fixture.fail_parameter = true;
    assert(cleomod::scm_vm::ReadNativeCallTokenFromHostApi(
        &context, cleomod::scm_vm::NativeCallReadKind::kF32, &value) != 0);
    fixture.fail_parameter = false;
    fixture.fail_variable = true;
    assert(cleomod::scm_vm::ReadNativeCallTokenFromHostApi(
        &context, cleomod::scm_vm::NativeCallReadKind::kResultF32, &value) != 0);
}

}  // namespace

int main() {
    TestTokenKindsUseTheCorrectHostCallbacks();
    TestBytecodeOpcodeCanUseHostApiDirectly();
    TestFullOpcodeConsumesFunctionTokenAndRejectsImageBaseMode();
    TestInvalidFunctionStillConsumesItsEncodedArguments();
    TestFunctionOperandSurvivesReusedReadParamStorage();
    TestHostOpcodeWritesTypedFloatResultToScriptVariable();
    TestHostOpcodeWritesI32AndSuppressesWritebackOnNativeFailure();
    TestHostAdapterSynchronizesNativeScriptCursor();
    TestRejectsNullAndUnavailableHostCallbacks();
}
