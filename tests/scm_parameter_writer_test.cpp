#include "../runtime/cleo_vm/scm_parameter_writer.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {

using namespace cleomod::scm_vm;

struct FakeAccess {
    uint32_t global_index = 0;
    uint32_t local_index = 0;
    bool read_ok = true;
    bool write_ok = true;
    int index_reads = 0;
    int number_variable_writes = 0;
    int string_variable_writes = 0;
    int number_array_writes = 0;
    int string_array_writes = 0;
    bool last_global = false;
    bool last_global_array = false;
    uint16_t last_variable_index = 0;
    uint16_t last_array_base = 0;
    int32_t last_element_index = -1;
    uint32_t last_scalar_bits = 0;
    std::vector<uint8_t> last_bytes;
};

bool ReadNumberVariable(
    void* context, bool is_global, uint16_t index, uint32_t* raw_bits) {
    auto* state = static_cast<FakeAccess*>(context);
    ++state->index_reads;
    state->last_global = is_global;
    state->last_variable_index = index;
    if (!state->read_ok || raw_bits == nullptr) return false;
    *raw_bits = is_global ? state->global_index : state->local_index;
    return true;
}

bool WriteNumberVariable(
    void* context, bool is_global, uint16_t index, uint32_t raw_bits) {
    auto* state = static_cast<FakeAccess*>(context);
    ++state->number_variable_writes;
    state->last_global = is_global;
    state->last_variable_index = index;
    if (!state->write_ok) return false;
    state->last_scalar_bits = raw_bits;
    return true;
}

bool WriteStringVariable(
    void* context, bool is_global, uint16_t index,
    const uint8_t* bytes, std::size_t width) {
    auto* state = static_cast<FakeAccess*>(context);
    ++state->string_variable_writes;
    state->last_global = is_global;
    state->last_variable_index = index;
    if (!state->write_ok || bytes == nullptr) return false;
    state->last_bytes.assign(bytes, bytes + width);
    return true;
}

bool WriteNumberArray(
    void* context, bool is_global, uint16_t base, int32_t index,
    uint32_t raw_bits) {
    auto* state = static_cast<FakeAccess*>(context);
    ++state->number_array_writes;
    state->last_global_array = is_global;
    state->last_array_base = base;
    state->last_element_index = index;
    if (!state->write_ok) return false;
    state->last_scalar_bits = raw_bits;
    return true;
}

bool WriteStringArray(
    void* context, bool is_global, uint16_t base, int32_t index,
    ScmArrayElementType, const uint8_t* bytes, std::size_t width) {
    auto* state = static_cast<FakeAccess*>(context);
    ++state->string_array_writes;
    state->last_global_array = is_global;
    state->last_array_base = base;
    state->last_element_index = index;
    if (!state->write_ok || bytes == nullptr) return false;
    state->last_bytes.assign(bytes, bytes + width);
    return true;
}

ScmParameterWriteAccess MakeAccess(FakeAccess* state) {
    ScmParameterWriteAccess access;
    access.context = state;
    access.read_number_variable = ReadNumberVariable;
    access.write_number_variable = WriteNumberVariable;
    access.write_string_variable = WriteStringVariable;
    access.write_number_array = WriteNumberArray;
    access.write_string_array = WriteStringArray;
    return access;
}

void TestGlobalAndLocalNumberVariableWrites() {
    FakeAccess state;
    auto access = MakeAccess(&state);
    ScmParameterValue value;
    value.kind = ScmParameterValueKind::kScalar32;
    value.scalar_bits = 0xDEADBEEFU;

    ScmParameterOperand destination;
    destination.type = ScmParameterType::kGlobalNumberVariable;
    destination.variable_index = 0x1020U;
    assert(WriteScmParameterOperand(&destination, &value, &access) ==
           ScmParameterWriteStatus::kOk);
    assert(state.last_global && state.last_variable_index == 0x1020U);
    assert(state.last_scalar_bits == 0xDEADBEEFU);

    destination.type = ScmParameterType::kLocalNumberVariable;
    destination.variable_index = 0x0030U;
    assert(WriteScmParameterOperand(&destination, &value, &access) ==
           ScmParameterWriteStatus::kOk);
    assert(!state.last_global && state.last_variable_index == 0x0030U);
    assert(state.number_variable_writes == 2);
}

void TestStringVariableWrite() {
    FakeAccess state;
    auto access = MakeAccess(&state);
    ScmParameterOperand destination;
    destination.type = ScmParameterType::kLocalLongStringVariable;
    destination.variable_index = 0x44U;

    ScmParameterValue value;
    value.kind = ScmParameterValueKind::kByteString;
    value.bytes.resize(16U);
    for (std::size_t i = 0; i < value.bytes.size(); ++i) {
        value.bytes[i] = static_cast<uint8_t>('a' + i);
    }

    assert(WriteScmParameterOperand(&destination, &value, &access) ==
           ScmParameterWriteStatus::kOk);
    assert(!state.last_global && state.last_variable_index == 0x44U);
    assert(state.last_bytes.size() == 16U);
    assert(state.last_bytes.front() == 'a' && state.last_bytes.back() == 'p');
}

void TestFloatNumberArrayWrite() {
    FakeAccess state;
    state.local_index = 2U;
    auto access = MakeAccess(&state);

    ScmParameterOperand destination;
    destination.type = ScmParameterType::kGlobalNumberArray;
    destination.array_base = 0x2345U;
    destination.array_index_variable = 0x0123U;
    destination.array_size = 4U;
    destination.array_element_type = ScmArrayElementType::kFloat;
    destination.array_index_is_global = false;

    ScmParameterValue value;
    value.kind = ScmParameterValueKind::kScalar32;
    value.scalar_bits = 0x3F800000U;

    assert(WriteScmParameterOperand(&destination, &value, &access) ==
           ScmParameterWriteStatus::kOk);
    assert(state.index_reads == 1 && !state.last_global);
    assert(state.number_array_writes == 1 && state.last_global_array);
    assert(state.last_array_base == 0x2345U);
    assert(state.last_element_index == 2);
    assert(state.last_scalar_bits == 0x3F800000U);
}

void TestShortStringArrayWrite() {
    FakeAccess state;
    state.global_index = 1U;
    auto access = MakeAccess(&state);

    ScmParameterOperand destination;
    destination.type = ScmParameterType::kLocalShortStringArray;
    destination.array_base = 0x5566U;
    destination.array_index_variable = 0x0042U;
    destination.array_size = 3U;
    destination.array_element_type = ScmArrayElementType::kShortString;
    destination.array_index_is_global = true;

    ScmParameterValue value;
    value.kind = ScmParameterValueKind::kByteString;
    value.bytes = {'C','L','E','O','4',0,0,0};

    assert(WriteScmParameterOperand(&destination, &value, &access) ==
           ScmParameterWriteStatus::kOk);
    assert(state.string_array_writes == 1 && !state.last_global_array);
    assert(state.last_array_base == 0x5566U);
    assert(state.last_element_index == 1);
    assert(state.last_bytes.size() == 8U && state.last_bytes[4] == '4');
}

void TestBoundsAndKindChecks() {
    FakeAccess state;
    state.global_index = 0xFFFFFFFFU;  // Negative signed index.
    auto access = MakeAccess(&state);

    ScmParameterOperand array;
    array.type = ScmParameterType::kGlobalNumberArray;
    array.array_size = 8U;
    array.array_element_type = ScmArrayElementType::kInteger;
    array.array_index_is_global = true;

    ScmParameterValue scalar;
    scalar.kind = ScmParameterValueKind::kScalar32;
    scalar.scalar_bits = 7U;
    assert(WriteScmParameterOperand(&array, &scalar, &access) ==
           ScmParameterWriteStatus::kArrayIndexOutOfRange);
    assert(state.number_array_writes == 0);

    ScmParameterOperand number_variable;
    number_variable.type = ScmParameterType::kGlobalNumberVariable;
    ScmParameterValue string_value;
    string_value.kind = ScmParameterValueKind::kByteString;
    assert(WriteScmParameterOperand(&number_variable, &string_value, &access) ==
           ScmParameterWriteStatus::kValueKindMismatch);

    ScmParameterOperand fixed_literal;
    fixed_literal.type = ScmParameterType::kStaticInt32;
    assert(WriteScmParameterOperand(&fixed_literal, &scalar, &access) ==
           ScmParameterWriteStatus::kUnsupportedDestination);
}

void TestCallbackAndWidthFailures() {
    FakeAccess state;
    auto access = MakeAccess(&state);
    state.write_ok = false;

    ScmParameterOperand destination;
    destination.type = ScmParameterType::kGlobalNumberVariable;
    ScmParameterValue scalar;
    scalar.kind = ScmParameterValueKind::kScalar32;
    scalar.scalar_bits = 1U;
    assert(WriteScmParameterOperand(&destination, &scalar, &access) ==
           ScmParameterWriteStatus::kVariableWriteFailed);

    destination.type = ScmParameterType::kGlobalShortStringVariable;
    ScmParameterValue bytes;
    bytes.kind = ScmParameterValueKind::kByteString;
    bytes.bytes.resize(7U);
    assert(WriteScmParameterOperand(&destination, &bytes, &access) ==
           ScmParameterWriteStatus::kInvalidStringWidth);

    access.write_number_variable = nullptr;
    assert(WriteScmParameterOperand(&destination, &scalar, &access) ==
           ScmParameterWriteStatus::kValueKindMismatch);
}

void TestInvalidArgumentsAndMissingCallbacks() {
    ScmParameterOperand destination;
    destination.type = ScmParameterType::kGlobalNumberVariable;
    ScmParameterValue value;
    value.kind = ScmParameterValueKind::kScalar32;
    ScmParameterWriteAccess access;

    assert(WriteScmParameterOperand(nullptr, &value, &access) ==
           ScmParameterWriteStatus::kInvalidArgument);
    assert(WriteScmParameterOperand(&destination, nullptr, &access) ==
           ScmParameterWriteStatus::kInvalidArgument);
    assert(WriteScmParameterOperand(&destination, &value, nullptr) ==
           ScmParameterWriteStatus::kInvalidArgument);
    assert(WriteScmParameterOperand(&destination, &value, &access) ==
           ScmParameterWriteStatus::kMissingCallback);
}

}  // namespace

int main() {
    TestGlobalAndLocalNumberVariableWrites();
    TestStringVariableWrite();
    TestFloatNumberArrayWrite();
    TestShortStringArrayWrite();
    TestBoundsAndKindChecks();
    TestCallbackAndWidthFailures();
    TestInvalidArgumentsAndMissingCallbacks();
}
