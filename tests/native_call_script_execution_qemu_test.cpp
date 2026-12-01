#include "../runtime/cleo_vm/native_call_script_execution.h"
#include "../runtime/arm64/aapcs64_argument_marshalling.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <vector>

#if defined(__aarch64__)
#include "../runtime/arm64/aapcs64_argument_marshalling.h"
#endif

namespace {

using cleomod::scm_vm::NativeCallReadKind;
using cleomod::scm_vm::NativeCallScriptExecutionStatus;

struct MockScript {
    std::vector<NativeCallReadKind> expected;
    std::vector<uint64_t> values;
    std::vector<NativeCallReadKind> observed;
    std::size_t next = 0U;
    bool fail_read = false;
    bool fail_native = false;
    uint32_t native_calls = 0U;
    uint32_t writebacks = 0U;
};

uint32_t FloatBits(float value) {
    uint32_t bits = 0U;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

int32_t ReadScriptToken(void* context, NativeCallReadKind kind, uint64_t* value) {
    auto* script = static_cast<MockScript*>(context);
    script->observed.push_back(kind);
    if (script->fail_read || script->next >= script->expected.size() ||
        script->next >= script->values.size() ||
        script->expected[script->next] != kind) return 1;
    *value = script->values[script->next++];
    return 0;
}

int32_t CallNative(void* context, uintptr_t function,
                   const cleo_arm64_native_argument_v1* arguments,
                   uint32_t count, cleo_arm64_native_result_v1* result) {
    auto* script = static_cast<MockScript*>(context);
    ++script->native_calls;
    if (script->fail_native) return 1;
#if defined(__aarch64__)
    return static_cast<int32_t>(cleomod::arm64::CallAapcs64TypedNative(
        function, arguments, count, result));
#else
    (void)function;
    (void)arguments;
    (void)count;
    if (result != nullptr && result->kind == CLEO_ARM64_ARGUMENT_F32) {
        result->value.f32 = 13.5F;  // Host test uses a deterministic native-call stub.
    }
    return 0;
#endif
}

int32_t WriteResult(void* context, uintptr_t destination, uint32_t kind,
                    const cleo_arm64_native_argument_value_v1* value) {
    auto* script = static_cast<MockScript*>(context);
    ++script->writebacks;
    if (destination == 0U || value == nullptr ||
        kind != CLEO_ARM64_ARGUMENT_F32) return 1;
    *reinterpret_cast<float*>(destination) = value->f32;
    return 0;
}

extern "C" float NativeTarget(int32_t integer_value, float float_value,
                              const uint32_t* pointed_value) {
    return static_cast<float>(integer_value) + float_value +
           static_cast<float>(*pointed_value);
}

cleo_arm64_host_api_v1 MakeHostApi(MockScript* script) {
    cleo_arm64_host_api_v1 api = {};
    api.struct_size = sizeof(api);
    api.abi_version = CLEO_ARM64_RUNTIME_ABI_V1;
    api.context = script;
    api.call_native = &CallNative;
    return api;
}

void TestEndToEndOrderedScriptNativeCall() {
    cleomod::scm_vm::NativeCallSignature signature;
    signature.arguments = {
        cleomod::scm_vm::NativeArgumentKind::kI32,
        cleomod::scm_vm::NativeArgumentKind::kF32,
        cleomod::scm_vm::NativeArgumentKind::kPointer};
    signature.tokens = {
        cleomod::scm_vm::NativeCallTokenKind::kI32,
        cleomod::scm_vm::NativeCallTokenKind::kResultF32,
        cleomod::scm_vm::NativeCallTokenKind::kF32,
        cleomod::scm_vm::NativeCallTokenKind::kPointer};
    signature.result_sink = cleomod::scm_vm::NativeResultSinkKind::kF32;

    uint32_t pointed_value = 7U;
    float result = 0.0F;
    MockScript script{
        {NativeCallReadKind::kI32, NativeCallReadKind::kResultF32,
         NativeCallReadKind::kF32, NativeCallReadKind::kPointer},
        {5U, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(&result)),
         FloatBits(1.5F),
         static_cast<uint64_t>(reinterpret_cast<uintptr_t>(&pointed_value))}};
    auto api = MakeHostApi(&script);

    const auto status = cleomod::scm_vm::ExecuteLegacyNativeCallFromScript(
        signature, &ReadScriptToken, &script, &api,
        reinterpret_cast<uintptr_t>(&NativeTarget), &WriteResult, &script);
    assert(status == NativeCallScriptExecutionStatus::kOk);
    assert((script.observed == script.expected));
    assert(script.next == script.values.size());
    assert(result == 13.5F);
    assert(script.native_calls == 1U && script.writebacks == 1U);
}

void TestReaderAndNativeFailuresSuppressLaterStages() {
    cleomod::scm_vm::NativeCallSignature signature;
    signature.arguments = {cleomod::scm_vm::NativeArgumentKind::kI32};
    signature.tokens = {
        cleomod::scm_vm::NativeCallTokenKind::kI32,
        cleomod::scm_vm::NativeCallTokenKind::kResultF32};
    signature.result_sink = cleomod::scm_vm::NativeResultSinkKind::kF32;

    float result = 19.0F;
    MockScript script{
        {NativeCallReadKind::kI32, NativeCallReadKind::kResultF32},
        {3U, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(&result))}};
    auto api = MakeHostApi(&script);
    script.fail_read = true;
    assert(cleomod::scm_vm::ExecuteLegacyNativeCallFromScript(
        signature, &ReadScriptToken, &script, &api,
        reinterpret_cast<uintptr_t>(&NativeTarget), &WriteResult, &script) ==
        NativeCallScriptExecutionStatus::kReadFailed);
    assert(script.native_calls == 0U && script.writebacks == 0U);
    assert(result == 19.0F);

    script.fail_read = false;
    script.next = 0U;
    script.observed.clear();
    script.fail_native = true;
    assert(cleomod::scm_vm::ExecuteLegacyNativeCallFromScript(
        signature, &ReadScriptToken, &script, &api,
        reinterpret_cast<uintptr_t>(&NativeTarget), &WriteResult, &script) ==
        NativeCallScriptExecutionStatus::kNativeCallFailed);
    assert(script.native_calls == 1U && script.writebacks == 0U);
    assert(result == 19.0F);
}

void TestRejectsInvalidEntryBeforeConsumingScript() {
    cleomod::scm_vm::NativeCallSignature signature;
    MockScript script;
    auto api = MakeHostApi(&script);
    assert(cleomod::scm_vm::ExecuteLegacyNativeCallFromScript(
        signature, &ReadScriptToken, &script, &api, 0U,
        nullptr, &script) == NativeCallScriptExecutionStatus::kInvalidFunction);
    assert(script.observed.empty());
    api.call_native = nullptr;
    assert(cleomod::scm_vm::ExecuteLegacyNativeCallFromScript(
        signature, &ReadScriptToken, &script, &api, 1U,
        nullptr, &script) == NativeCallScriptExecutionStatus::kInvalidInput);
    assert(script.observed.empty());
}

}  // namespace

int main() {
    TestEndToEndOrderedScriptNativeCall();
    TestReaderAndNativeFailuresSuppressLaterStages();
    TestRejectsInvalidEntryBeforeConsumingScript();
}
