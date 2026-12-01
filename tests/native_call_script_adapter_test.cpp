#include "../runtime/cleo_vm/native_call_script_adapter.h"

#include <cassert>
#include <cstdint>
#include <vector>

namespace {

using cleomod::scm_vm::NativeCallReadKind;
using cleomod::scm_vm::NativeCallAdapterStatus;

struct ReaderState {
    std::vector<NativeCallReadKind> expected;
    std::vector<uint64_t> values;
    std::vector<NativeCallReadKind> observed;
    std::size_t index = 0U;
    std::size_t fail_at = static_cast<std::size_t>(-1);
};

int32_t ReadToken(void* context, NativeCallReadKind kind, uint64_t* value) {
    auto* state = static_cast<ReaderState*>(context);
    state->observed.push_back(kind);
    if (state->index == state->fail_at ||
        state->index >= state->values.size() ||
        state->index >= state->expected.size() ||
        state->expected[state->index] != kind) return 1;
    *value = state->values[state->index++];
    return 0;
}

void TestPreservesInterleavedReadOrderAndWidePointers() {
    cleomod::scm_vm::NativeCallSignature signature;
    signature.arguments = {
        cleomod::scm_vm::NativeArgumentKind::kI32,
        cleomod::scm_vm::NativeArgumentKind::kF32,
        cleomod::scm_vm::NativeArgumentKind::kPointer};
    signature.tokens = {
        cleomod::scm_vm::NativeCallTokenKind::kI32,
        cleomod::scm_vm::NativeCallTokenKind::kResultI32,
        cleomod::scm_vm::NativeCallTokenKind::kF32,
        cleomod::scm_vm::NativeCallTokenKind::kPointer};
    signature.result_sink = cleomod::scm_vm::NativeResultSinkKind::kI32;

    constexpr uint64_t wide_result = 0x1234567887654321ULL;
    constexpr uint64_t wide_reference = 0x2345678998765432ULL;
    ReaderState state{
        {NativeCallReadKind::kI32, NativeCallReadKind::kResultI32,
         NativeCallReadKind::kF32, NativeCallReadKind::kPointer},
        {17U, wide_result, 0x3FA00000U, wide_reference}, {}, 0U,
        static_cast<std::size_t>(-1)};
    cleomod::scm_vm::NativeCallPlan plan;
    assert(cleomod::scm_vm::ReadAndPrepareLegacyNativeCall(
        signature, &ReadToken, &state, &plan) == NativeCallAdapterStatus::kOk);
    assert(state.observed == state.expected);
    assert(plan.arguments.size() == 3U);
    assert(plan.result_destination == static_cast<uintptr_t>(wide_result));
    assert(plan.arguments[2].value.pointer == static_cast<uintptr_t>(wide_reference));
}

void TestReadFailureAndMalformedStreamAreTransactional() {
    cleomod::scm_vm::NativeCallSignature signature;
    signature.arguments = {cleomod::scm_vm::NativeArgumentKind::kI32};
    signature.tokens = {cleomod::scm_vm::NativeCallTokenKind::kI32};
    ReaderState state{{NativeCallReadKind::kI32}, {8U}, {}, 0U,
                      static_cast<std::size_t>(-1)};
    state.fail_at = 0U;
    cleomod::scm_vm::NativeCallPlan plan;
    plan.arguments.resize(2U);
    assert(cleomod::scm_vm::ReadAndPrepareLegacyNativeCall(
        signature, &ReadToken, &state, &plan) == NativeCallAdapterStatus::kReadFailed);
    assert(plan.arguments.empty());

    signature.tokens.push_back(cleomod::scm_vm::NativeCallTokenKind::kResultF32);
    signature.result_sink = cleomod::scm_vm::NativeResultSinkKind::kNone;
    state.fail_at = static_cast<std::size_t>(-1);
    state.index = 0U;
    state.observed.clear();
    state.expected.push_back(NativeCallReadKind::kResultF32);
    state.values.push_back(0x1000U);
    assert(cleomod::scm_vm::ReadAndPrepareLegacyNativeCall(
        signature, &ReadToken, &state, &plan) ==
        NativeCallAdapterStatus::kMalformedTokenStream);
    assert(plan.arguments.empty());
}

void TestRejectsNullPointerAndMissingReader() {
    cleomod::scm_vm::NativeCallSignature signature;
    signature.arguments = {cleomod::scm_vm::NativeArgumentKind::kPointer};
    signature.tokens = {cleomod::scm_vm::NativeCallTokenKind::kPointer};
    ReaderState state{{NativeCallReadKind::kPointer}, {0U}, {}, 0U,
                      static_cast<std::size_t>(-1)};
    cleomod::scm_vm::NativeCallPlan plan;
    assert(cleomod::scm_vm::ReadAndPrepareLegacyNativeCall(
        signature, &ReadToken, &state, &plan) == NativeCallAdapterStatus::kNullPointer);
    assert(cleomod::scm_vm::ReadAndPrepareLegacyNativeCall(
        signature, nullptr, &state, &plan) == NativeCallAdapterStatus::kInvalidInput);
}

}  // namespace

int main() {
    TestPreservesInterleavedReadOrderAndWidePointers();
    TestReadFailureAndMalformedStreamAreTransactional();
    TestRejectsNullPointerAndMissingReader();
}
