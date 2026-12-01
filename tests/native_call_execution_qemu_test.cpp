#include "../runtime/cleo_vm/native_call_execution.h"
#include "../runtime/cleo_vm/native_call_signature.h"
#include "../runtime/arm64/aapcs64_argument_marshalling.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {

struct TestContext {
    uint32_t native_calls = 0U;
    uint32_t writebacks = 0U;
    bool fail_native_call = false;
    bool fail_writeback = false;
};

uint32_t FloatBits(float value) {
    uint32_t bits = 0U;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

void AppendToken(std::vector<uint8_t>* bytecode, const char* token) {
    const std::size_t start = bytecode->size();
    bytecode->resize(start + 8U, 0U);
    for (std::size_t i = 0; token[i] != '\0'; ++i) {
        assert(i < 8U);
        (*bytecode)[start + i] = static_cast<uint8_t>(token[i]);
    }
}

int32_t TestCallNative(void* context, uintptr_t function_address,
    const cleo_arm64_native_argument_v1* arguments, uint32_t argument_count,
    cleo_arm64_native_result_v1* result) {
    auto* state = static_cast<TestContext*>(context);
    ++state->native_calls;
    if (state->fail_native_call) return 1;
    return static_cast<int32_t>(cleomod::arm64::CallAapcs64TypedNative(
        function_address, arguments, argument_count, result));
}

int32_t TestWriteback(void* context, uintptr_t destination, uint32_t result_kind,
    const cleo_arm64_native_argument_value_v1* result_value) {
    auto* state = static_cast<TestContext*>(context);
    ++state->writebacks;
    if (state->fail_writeback || destination == 0U || result_value == nullptr) return 1;
    if (result_kind == CLEO_ARM64_ARGUMENT_I32) {
        *reinterpret_cast<int32_t*>(destination) = result_value->i32;
        return 0;
    }
    if (result_kind == CLEO_ARM64_ARGUMENT_F32) {
        *reinterpret_cast<float*>(destination) = result_value->f32;
        return 0;
    }
    return 1;
}

extern "C" float FloatNativeTarget(int32_t integer_value, float float_value,
                                    const uint32_t* reference_value) {
    return static_cast<float>(integer_value) + float_value +
           static_cast<float>(*reference_value);
}
extern "C" int32_t IntegerNativeTarget(int32_t integer_value,
                                        const uint32_t* reference_value) {
    return integer_value + static_cast<int32_t>(*reference_value);
}

extern "C" int32_t IntegerOnlyNativeTarget(int32_t integer_value) {
    return integer_value * 3;
}

cleo_arm64_host_api_v1 MakeHostApi(TestContext* context) {
    cleo_arm64_host_api_v1 api = {};
    api.struct_size = sizeof(api);
    api.abi_version = CLEO_ARM64_RUNTIME_ABI_V1;
    api.context = context;
    api.call_native = &TestCallNative;
    return api;
}

cleomod::scm_vm::NativeCallPlan MakePlan(const std::vector<uint8_t>& bytes,
    const uint64_t* values, std::size_t value_count, uintptr_t destination) {
    const auto decoded = cleomod::scm_vm::DecodeLegacyNativeCallSignature(
        bytes.data(), bytes.size(), 0U);
    assert(decoded.status == cleomod::scm_vm::SignatureDecodeStatus::kOk);
    cleomod::scm_vm::NativeCallPlan plan;
    assert(cleomod::scm_vm::PrepareLegacyNativeCall(
        decoded.signature, values, value_count, destination, &plan) ==
        cleomod::scm_vm::NativeCallMarshalStatus::kOk);
    return plan;
}

void TestEndToEndF32Result() {
    std::vector<uint8_t> bytes;
    AppendToken(&bytes, "i"); AppendToken(&bytes, "f");
    AppendToken(&bytes, "ref"); AppendToken(&bytes, "resf");
    bytes.push_back(0U);
    uint32_t reference_value = 9U;
    float destination = 0.0F;
    const uint64_t raw[] = {7U, FloatBits(1.5F),
        static_cast<uint64_t>(reinterpret_cast<uintptr_t>(&reference_value))};
    auto plan = MakePlan(bytes, raw, 3U, reinterpret_cast<uintptr_t>(&destination));
    TestContext context;
    auto api = MakeHostApi(&context);
    const auto status = cleomod::scm_vm::ExecuteLegacyNativeCall(
        &api, reinterpret_cast<uintptr_t>(&FloatNativeTarget), plan,
        &TestWriteback, &context);
    assert(status == cleomod::scm_vm::NativeCallExecutionStatus::kOk);
    assert(destination == 17.5F);
    assert(context.native_calls == 1U && context.writebacks == 1U);
}

void TestEndToEndI32ResultAndWideReference() {
    std::vector<uint8_t> bytes;
    AppendToken(&bytes, "i"); AppendToken(&bytes, "ref");
    AppendToken(&bytes, "resi"); bytes.push_back(0U);
    uint64_t payload[2] = {0x1122334455667788ULL, 0x99AABBCCDDEEFF00ULL};
    const uintptr_t ref = reinterpret_cast<uintptr_t>(payload);
    assert(ref > UINT32_MAX);
    int32_t destination = 0;
    const uint64_t raw[] = {13U, static_cast<uint64_t>(ref)};
    auto plan = MakePlan(bytes, raw, 2U, reinterpret_cast<uintptr_t>(&destination));
    TestContext context;
    auto api = MakeHostApi(&context);
    const auto status = cleomod::scm_vm::ExecuteLegacyNativeCall(
        &api, reinterpret_cast<uintptr_t>(&IntegerNativeTarget), plan,
        &TestWriteback, &context);
    assert(status == cleomod::scm_vm::NativeCallExecutionStatus::kOk);
    assert(destination == 13 + static_cast<int32_t>(payload[0] & 0xFFFFFFFFU));
    assert(context.native_calls == 1U && context.writebacks == 1U);
}

void TestCallFailureSuppressesWriteback() {
    std::vector<uint8_t> bytes;
    AppendToken(&bytes, "i"); AppendToken(&bytes, "resi"); bytes.push_back(0U);
    const uint64_t raw[] = {3U};
    int32_t destination = 101;
    auto plan = MakePlan(bytes, raw, 1U, reinterpret_cast<uintptr_t>(&destination));
    TestContext context;
    context.fail_native_call = true;
    auto api = MakeHostApi(&context);
    const auto status = cleomod::scm_vm::ExecuteLegacyNativeCall(
        &api, reinterpret_cast<uintptr_t>(&IntegerNativeTarget), plan,
        &TestWriteback, &context);
    assert(status == cleomod::scm_vm::NativeCallExecutionStatus::kNativeCallFailed);
    assert(destination == 101);
    assert(context.native_calls == 1U && context.writebacks == 0U);
}

void TestWritebackFailureIsReported() {
    std::vector<uint8_t> bytes;
    AppendToken(&bytes, "i");
    AppendToken(&bytes, "resi");
    bytes.push_back(0U);
    const uint64_t raw[] = {12U};
    int32_t destination = 44;
    auto plan = MakePlan(bytes, raw, 1U, reinterpret_cast<uintptr_t>(&destination));

    TestContext context;
    context.fail_writeback = true;
    auto api = MakeHostApi(&context);
    const auto status = cleomod::scm_vm::ExecuteLegacyNativeCall(
        &api, reinterpret_cast<uintptr_t>(&IntegerOnlyNativeTarget), plan,
        &TestWriteback, &context);
    assert(status == cleomod::scm_vm::NativeCallExecutionStatus::kResultWritebackFailed);
    assert(destination == 44);
    assert(context.native_calls == 1U && context.writebacks == 1U);
}

void TestNoResultSinkAndMalformedInput() {
    std::vector<uint8_t> bytes;
    AppendToken(&bytes, "i"); bytes.push_back(0U);
    const uint64_t raw[] = {5U};
    auto plan = MakePlan(bytes, raw, 1U, 0U);
    TestContext context;
    auto api = MakeHostApi(&context);
    assert(cleomod::scm_vm::ExecuteLegacyNativeCall(
        &api, reinterpret_cast<uintptr_t>(&IntegerOnlyNativeTarget), plan,
        nullptr, &context) == cleomod::scm_vm::NativeCallExecutionStatus::kOk);

    auto no_call = api;
    no_call.call_native = nullptr;
    assert(cleomod::scm_vm::ExecuteLegacyNativeCall(
        &no_call, reinterpret_cast<uintptr_t>(&IntegerOnlyNativeTarget), plan,
        nullptr, &context) == cleomod::scm_vm::NativeCallExecutionStatus::kInvalidInput);
    assert(cleomod::scm_vm::ExecuteLegacyNativeCall(
        &api, 0U, plan, nullptr, &context) ==
        cleomod::scm_vm::NativeCallExecutionStatus::kInvalidFunction);
    plan.arguments[0].reserved = 1U;
    assert(cleomod::scm_vm::ExecuteLegacyNativeCall(
        &api, reinterpret_cast<uintptr_t>(&IntegerOnlyNativeTarget), plan,
        nullptr, &context) == cleomod::scm_vm::NativeCallExecutionStatus::kInvalidPlan);
}

}  // namespace

int main() {
    TestEndToEndF32Result();
    TestEndToEndI32ResultAndWideReference();
    TestCallFailureSuppressesWriteback();
    TestWritebackFailureIsReported();
    TestNoResultSinkAndMalformedInput();
}
