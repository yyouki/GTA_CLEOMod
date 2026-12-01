#include "../runtime/cleo_vm/scm_parameter_write_transaction.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace {
using namespace cleomod::scm_vm;

struct FakeTransaction {
    bool begin_ok = true;
    bool commit_ok = true;
    std::size_t fail_stage = 0U;
    std::size_t stage_calls = 0U;
    std::size_t begin_calls = 0U;
    std::size_t commit_calls = 0U;
    std::size_t rollback_calls = 0U;
    std::vector<ScmParameterType> staged_types;
    std::vector<uint32_t> staged_scalars;
};

bool Begin(void* context) {
    auto* state = static_cast<FakeTransaction*>(context);
    ++state->begin_calls;
    return state->begin_ok;
}

bool Stage(
    void* context, const ScmParameterOperand* destination,
    const ScmParameterValue* value) {
    auto* state = static_cast<FakeTransaction*>(context);
    ++state->stage_calls;
    if (destination == nullptr || value == nullptr ||
        state->stage_calls == state->fail_stage) {
        return false;
    }
    state->staged_types.push_back(destination->type);
    if (value->kind == ScmParameterValueKind::kScalar32) {
        state->staged_scalars.push_back(value->scalar_bits);
    }
    return true;
}

bool Commit(void* context) {
    auto* state = static_cast<FakeTransaction*>(context);
    ++state->commit_calls;
    return state->commit_ok;
}

void Rollback(void* context) {
    auto* state = static_cast<FakeTransaction*>(context);
    ++state->rollback_calls;
    state->staged_types.clear();
    state->staged_scalars.clear();
}

ScmParameterWriteTransactionAccess MakeAccess(FakeTransaction* state) {
    ScmParameterWriteTransactionAccess access;
    access.context = state;
    access.begin = Begin;
    access.stage = Stage;
    access.commit = Commit;
    access.rollback = Rollback;
    return access;
}

ScmCollectedParameter MakeOutput(ScmParameterType type, uint16_t index) {
    ScmCollectedParameter parameter;
    parameter.role = ScmParameterRole::kOutput;
    parameter.operand.type = type;
    parameter.operand.variable_index = index;
    return parameter;
}

ScmParameterValue Scalar(uint32_t bits) {
    ScmParameterValue value;
    value.kind = ScmParameterValueKind::kScalar32;
    value.scalar_bits = bits;
    return value;
}

void TestSuccessfulOrderedCommit() {
    ScmCollectedParameter parameters[] = {
        MakeOutput(ScmParameterType::kGlobalNumberVariable, 4U),
        MakeOutput(ScmParameterType::kLocalNumberVariable, 8U)
    };
    const ScmParameterValue values[] = {Scalar(0x11111111U), Scalar(0x22222222U)};
    FakeTransaction state;
    const auto access = MakeAccess(&state);

    assert(WriteScmParameterOutputsTransactional(
        parameters, 2U, values, 2U, &access) ==
        ScmParameterBatchWriteStatus::kOk);
    assert(state.begin_calls == 1U && state.stage_calls == 2U);
    assert(state.commit_calls == 1U && state.rollback_calls == 0U);
    assert(state.staged_types[0] == ScmParameterType::kGlobalNumberVariable);
    assert(state.staged_types[1] == ScmParameterType::kLocalNumberVariable);
    assert(state.staged_scalars[0] == 0x11111111U);
    assert(state.staged_scalars[1] == 0x22222222U);
}

void TestStageFailureRollsBackWholeBatch() {
    ScmCollectedParameter parameters[] = {
        MakeOutput(ScmParameterType::kGlobalNumberVariable, 1U),
        MakeOutput(ScmParameterType::kLocalNumberVariable, 2U)
    };
    const ScmParameterValue values[] = {Scalar(1U), Scalar(2U)};
    FakeTransaction state;
    state.fail_stage = 2U;
    const auto access = MakeAccess(&state);

    assert(WriteScmParameterOutputsTransactional(
        parameters, 2U, values, 2U, &access) ==
        ScmParameterBatchWriteStatus::kStageFailed);
    assert(state.begin_calls == 1U && state.stage_calls == 2U);
    assert(state.commit_calls == 0U && state.rollback_calls == 1U);
    assert(state.staged_types.empty());
}

void TestCommitFailureRollsBackWholeBatch() {
    ScmCollectedParameter parameters[] = {
        MakeOutput(ScmParameterType::kGlobalNumberVariable, 1U)
    };
    const ScmParameterValue values[] = {Scalar(3U)};
    FakeTransaction state;
    state.commit_ok = false;
    const auto access = MakeAccess(&state);

    assert(WriteScmParameterOutputsTransactional(
        parameters, 1U, values, 1U, &access) ==
        ScmParameterBatchWriteStatus::kCommitFailed);
    assert(state.commit_calls == 1U && state.rollback_calls == 1U);
}

void TestBeginFailureCleansUpTransactionState() {
    ScmCollectedParameter parameters[] = {
        MakeOutput(ScmParameterType::kGlobalNumberVariable, 1U)
    };
    const ScmParameterValue values[] = {Scalar(9U)};
    FakeTransaction state;
    state.begin_ok = false;
    const auto access = MakeAccess(&state);

    assert(WriteScmParameterOutputsTransactional(
        parameters, 1U, values, 1U, &access) ==
        ScmParameterBatchWriteStatus::kBeginFailed);
    assert(state.begin_calls == 1U && state.stage_calls == 0U);
    assert(state.commit_calls == 0U && state.rollback_calls == 1U);
}

void TestPreflightRejectsWithoutStartingTransaction() {
    ScmCollectedParameter parameters[] = {
        MakeOutput(ScmParameterType::kGlobalNumberVariable, 1U)
    };
    ScmParameterValue values[] = {ScmParameterValue{}};
    values[0].kind = ScmParameterValueKind::kByteString;
    values[0].bytes = {'x'};
    FakeTransaction state;
    const auto access = MakeAccess(&state);

    assert(WriteScmParameterOutputsTransactional(
        parameters, 1U, values, 1U, &access) ==
        ScmParameterBatchWriteStatus::kValueKindMismatch);
    assert(state.begin_calls == 0U && state.stage_calls == 0U);
}

void TestCountAndDescriptorValidation() {
    ScmCollectedParameter parameter =
        MakeOutput(ScmParameterType::kGlobalNumberArray, 0U);
    parameter.operand.array_size = 4U;
    parameter.operand.array_element_type = ScmArrayElementType::kLongString;
    const ScmParameterValue value = Scalar(5U);
    FakeTransaction state;
    const auto access = MakeAccess(&state);

    assert(WriteScmParameterOutputsTransactional(
        &parameter, 1U, &value, 0U, &access) ==
        ScmParameterBatchWriteStatus::kOutputCountMismatch);
    assert(state.begin_calls == 0U);
    assert(WriteScmParameterOutputsTransactional(
        &parameter, 1U, &value, 1U, &access) ==
        ScmParameterBatchWriteStatus::kInvalidArrayDescriptor);
    assert(state.begin_calls == 0U);
}

void TestNoOutputNeedsNoTransaction() {
    ScmCollectedParameter input;
    input.role = ScmParameterRole::kInput;
    assert(WriteScmParameterOutputsTransactional(
        &input, 1U, nullptr, 0U, nullptr) ==
        ScmParameterBatchWriteStatus::kOk);
}

}  // namespace

int main() {
    TestSuccessfulOrderedCommit();
    TestStageFailureRollsBackWholeBatch();
    TestBeginFailureCleansUpTransactionState();
    TestCommitFailureRollsBackWholeBatch();
    TestPreflightRejectsWithoutStartingTransaction();
    TestCountAndDescriptorValidation();
    TestNoOutputNeedsNoTransaction();
}
