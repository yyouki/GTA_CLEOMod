#include "../runtime/cleo_vm/scm_parameter_sequence.h"

#include <cassert>
#include <cstdint>
#include <vector>

namespace {
using namespace cleomod::scm_vm;

bool ReadNumber(void*, bool is_global, uint16_t index, uint32_t* value) {
    if (value == nullptr) return false;
    *value = (is_global ? 0x10000U : 0U) + index;
    return true;
}

ScmParameterReadAccess MakeReadAccess() {
    ScmParameterReadAccess access;
    access.read_number_variable = ReadNumber;
    return access;
}

void TestInputAndOutputCollection() {
    // Static int32 42, followed by a local number-variable destination 0x1234.
    const uint8_t code[] = {
        1, 42, 0, 0, 0,
        3, 0x34, 0x12
    };
    BytecodeCursor cursor(code, sizeof(code));
    const ScmParameterRole roles[] = {
        ScmParameterRole::kInput, ScmParameterRole::kOutput
    };
    std::vector<ScmCollectedParameter> output;
    const auto access = MakeReadAccess();

    assert(CollectScmParameterSequence(
        &cursor, roles, 2, &access, &output) ==
        ScmParameterCollectStatus::kOk);
    assert(cursor.position() == sizeof(code));
    assert(output.size() == 2);
    assert(output[0].value.kind == ScmParameterValueKind::kScalar32);
    assert(output[0].value.scalar_bits == 42U);
    assert(output[1].operand.type == ScmParameterType::kLocalNumberVariable);
    assert(output[1].operand.variable_index == 0x1234U);
}

void TestVariableInputResolution() {
    const uint8_t code[] = {2, 0x78, 0x56};
    BytecodeCursor cursor(code, sizeof(code));
    const ScmParameterRole roles[] = {ScmParameterRole::kInput};
    std::vector<ScmCollectedParameter> output;
    const auto access = MakeReadAccess();

    assert(CollectScmParameterSequence(
        &cursor, roles, 1, &access, &output) ==
        ScmParameterCollectStatus::kOk);
    assert(output[0].value.scalar_bits == 0x15678U);
}

void TestMalformedSequenceIsTransactional() {
    const uint8_t code[] = {1, 1, 0, 0, 0, 2}; // Truncated variable index.
    BytecodeCursor cursor(code, sizeof(code));
    const ScmParameterRole roles[] = {
        ScmParameterRole::kInput, ScmParameterRole::kOutput
    };
    std::vector<ScmCollectedParameter> output(1);
    output[0].operand.variable_index = 0xBEEFU;
    const auto access = MakeReadAccess();

    assert(CollectScmParameterSequence(
        &cursor, roles, 2, &access, &output) ==
        ScmParameterCollectStatus::kDecodeFailed);
    assert(cursor.position() == 0U);
    assert(output.size() == 1U);
    assert(output[0].operand.variable_index == 0xBEEFU);
}

void TestInvalidOutputDoesNotCommit() {
    const uint8_t code[] = {1, 7, 0, 0, 0};
    BytecodeCursor cursor(code, sizeof(code));
    const ScmParameterRole roles[] = {ScmParameterRole::kOutput};
    std::vector<ScmCollectedParameter> output;
    const auto access = MakeReadAccess();

    assert(CollectScmParameterSequence(
        &cursor, roles, 1, &access, &output) ==
        ScmParameterCollectStatus::kInvalidOutputDestination);
    assert(cursor.position() == 0U);
    assert(output.empty());
}

void TestMissingInputAdapterDoesNotCommit() {
    const uint8_t code[] = {2, 0x01, 0x00};
    BytecodeCursor cursor(code, sizeof(code));
    const ScmParameterRole roles[] = {ScmParameterRole::kInput};
    std::vector<ScmCollectedParameter> output;
    ScmParameterReadAccess access;

    assert(CollectScmParameterSequence(
        &cursor, roles, 1, &access, &output) ==
        ScmParameterCollectStatus::kInputResolveFailed);
    assert(cursor.position() == 0U);
    assert(output.empty());
}

void TestZeroArguments() {
    BytecodeCursor cursor(nullptr, 0);
    std::vector<ScmCollectedParameter> output;
    assert(CollectScmParameterSequence(
        &cursor, nullptr, 0, nullptr, &output) ==
        ScmParameterCollectStatus::kInvalidArgument);
}

}  // namespace

int main() {
    TestInputAndOutputCollection();
    TestVariableInputResolution();
    TestMalformedSequenceIsTransactional();
    TestInvalidOutputDoesNotCommit();
    TestMissingInputAdapterDoesNotCommit();
    TestZeroArguments();
}
