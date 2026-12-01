#include "../runtime/cleo_vm/native_call_host_adapter.h"

#include <cassert>
#include <cstdint>

namespace {

struct HostScriptFixture {
    void* expected_script = reinterpret_cast<void*>(static_cast<uintptr_t>(0x1234U));
    cleo_arm64_data_v1 parameters[2] = {};
    cleo_arm64_data_v1 variables[3] = {};
    uint32_t parameter_reads = 0U;
    uint32_t variable_reads = 0U;
    bool fail_parameter = false;
    bool fail_variable = false;
};

cleo_arm64_data_v1* ReadParam(void* context, void* script_handle) {
    auto* fixture = static_cast<HostScriptFixture*>(context);
    if (script_handle != fixture->expected_script || fixture->fail_parameter ||
        fixture->parameter_reads >= 2U) return nullptr;
    return &fixture->parameters[fixture->parameter_reads++];
}

cleo_arm64_data_v1* GetScriptVariable(void* context, void* script_handle) {
    auto* fixture = static_cast<HostScriptFixture*>(context);
    if (script_handle != fixture->expected_script || fixture->fail_variable ||
        fixture->variable_reads >= 3U) return nullptr;
    return &fixture->variables[fixture->variable_reads++];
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

void TestRejectsNullAndUnavailableHostCallbacks() {
    uint64_t value = 0U;
    HostScriptFixture fixture;
    cleo_arm64_host_api_v1 api = {};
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
    TestRejectsNullAndUnavailableHostCallbacks();
}
