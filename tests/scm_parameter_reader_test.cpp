#include "../runtime/cleo_vm/scm_parameter_reader.h"
#include <cassert>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {
using namespace cleomod::scm_vm;

struct Fake {
    uint32_t global_number = 0, local_number = 0, array_number = 0;
    bool variable_ok = true, array_ok = true;
    int number_variable_reads = 0, string_variable_reads = 0;
    int number_array_reads = 0, string_array_reads = 0;
    bool last_global = false, last_global_array = false;
    uint16_t last_variable_index = 0, last_array_base = 0;
    int32_t last_element_index = -1;
    std::vector<uint8_t> string_value;
};

bool ReadNumberVariable(void* p, bool global, uint16_t index, uint32_t* out) {
    auto* f = static_cast<Fake*>(p);
    ++f->number_variable_reads;
    f->last_global = global;
    f->last_variable_index = index;
    if (!f->variable_ok || out == nullptr) return false;
    *out = global ? f->global_number : f->local_number;
    return true;
}
bool ReadStringVariable(
    void* p, bool global, uint16_t index, uint8_t* out, std::size_t width) {
    auto* f = static_cast<Fake*>(p);
    ++f->string_variable_reads;
    f->last_global = global;
    f->last_variable_index = index;
    if (!f->variable_ok || out == nullptr || f->string_value.size() < width) {
        return false;
    }
    std::memcpy(out, f->string_value.data(), width);
    return true;
}
bool ReadNumberArray(
    void* p, bool global, uint16_t base, int32_t index, uint32_t* out) {
    auto* f = static_cast<Fake*>(p);
    ++f->number_array_reads;
    f->last_global_array = global;
    f->last_array_base = base;
    f->last_element_index = index;
    if (!f->array_ok || out == nullptr) return false;
    *out = f->array_number;
    return true;
}
bool ReadStringArray(
    void* p, bool global, uint16_t base, int32_t index,
    ScmArrayElementType, uint8_t* out, std::size_t width) {
    auto* f = static_cast<Fake*>(p);
    ++f->string_array_reads;
    f->last_global_array = global;
    f->last_array_base = base;
    f->last_element_index = index;
    if (!f->array_ok || out == nullptr || f->string_value.size() < width) {
        return false;
    }
    std::memcpy(out, f->string_value.data(), width);
    return true;
}
ScmParameterReadAccess MakeAccess(Fake* f) {
    ScmParameterReadAccess a;
    a.context = f;
    a.read_number_variable = ReadNumberVariable;
    a.read_string_variable = ReadStringVariable;
    a.read_number_array = ReadNumberArray;
    a.read_string_array = ReadStringArray;
    return a;
}

void TestDecodeThenResolveEndToEnd() {
    const uint8_t bytecode[] = {1, 0x78, 0x56, 0x34, 0x12};
    BytecodeCursor cursor(bytecode, sizeof(bytecode));
    ScmParameterOperand operand;
    ScmParameterValue value;

    assert(ReadScmParameterOperand(&cursor, &operand) ==
           ScmParameterDecodeStatus::kOk);
    assert(cursor.position() == sizeof(bytecode));
    assert(ResolveScmParameterOperand(&operand, nullptr, &value) ==
           ScmParameterResolveStatus::kOk);
    assert(value.kind == ScmParameterValueKind::kScalar32);
    assert(value.scalar_bits == 0x12345678U);
}

void TestStaticValueWithoutAdapter() {
    ScmParameterOperand op;
    op.type = ScmParameterType::kStaticFloat;
    op.immediate_bits = 0x3F800000U;
    ScmParameterValue v;
    assert(ResolveScmParameterOperand(&op, nullptr, &v) == ScmParameterResolveStatus::kOk);
    assert(v.kind == ScmParameterValueKind::kScalar32);
    assert(v.scalar_bits == 0x3F800000U);
}
void TestGlobalAndLocalVariables() {
    Fake f;
    f.global_number = 0x12345678U;
    f.local_number = 0x89ABCDEFU;
    auto a = MakeAccess(&f);
    ScmParameterValue v;
    ScmParameterOperand op;
    op.type = ScmParameterType::kGlobalNumberVariable;
    op.variable_index = 0x1200U;
    assert(ResolveScmParameterOperand(&op, &a, &v) == ScmParameterResolveStatus::kOk);
    assert(v.scalar_bits == 0x12345678U && f.last_global && f.last_variable_index == 0x1200U);
    op.type = ScmParameterType::kLocalNumberVariable;
    op.variable_index = 0x34U;
    assert(ResolveScmParameterOperand(&op, &a, &v) == ScmParameterResolveStatus::kOk);
    assert(v.scalar_bits == 0x89ABCDEFU && !f.last_global && f.last_variable_index == 0x34U);
}
void TestStringVariable() {
    Fake f;
    f.string_value = {'C','L','E','O','4',0,0,0};
    auto a = MakeAccess(&f);
    ScmParameterOperand op;
    op.type = ScmParameterType::kLocalShortStringVariable;
    op.variable_index = 17U;
    ScmParameterValue v;
    assert(ResolveScmParameterOperand(&op, &a, &v) == ScmParameterResolveStatus::kOk);
    assert(v.kind == ScmParameterValueKind::kByteString && v.bytes.size() == 8U);
    assert(v.bytes[0] == 'C' && v.bytes[4] == '4' && !f.last_global);
}
void TestFloatNumberArray() {
    Fake f;
    f.global_number = 3U;
    f.array_number = 0x3F800000U;
    auto a = MakeAccess(&f);
    ScmParameterOperand op;
    op.type = ScmParameterType::kLocalNumberArray;
    op.array_base = 0x3456U;
    op.array_index_variable = 0x0102U;
    op.array_size = 4U;
    op.array_element_type = ScmArrayElementType::kFloat;
    op.array_index_is_global = true;
    ScmParameterValue v;
    assert(ResolveScmParameterOperand(&op, &a, &v) == ScmParameterResolveStatus::kOk);
    assert(v.kind == ScmParameterValueKind::kScalar32 && v.scalar_bits == 0x3F800000U);
    assert(f.number_variable_reads == 1 && f.last_global && f.last_variable_index == 0x0102U);
    assert(f.number_array_reads == 1 && !f.last_global_array);
    assert(f.last_array_base == 0x3456U && f.last_element_index == 3);
}
void TestLongStringArray() {
    Fake f;
    f.global_number = 1U;
    f.string_value.resize(16U);
    for (std::size_t i=0; i<f.string_value.size(); ++i) f.string_value[i] = static_cast<uint8_t>('A'+i);
    auto a = MakeAccess(&f);
    ScmParameterOperand op;
    op.type = ScmParameterType::kGlobalLongStringArray;
    op.array_base = 0x2000U;
    op.array_index_variable = 0x10U;
    op.array_size = 3U;
    op.array_element_type = ScmArrayElementType::kLongString;
    op.array_index_is_global = true;
    ScmParameterValue v;
    assert(ResolveScmParameterOperand(&op, &a, &v) == ScmParameterResolveStatus::kOk);
    assert(v.kind == ScmParameterValueKind::kByteString && v.bytes.size() == 16U);
    assert(v.bytes.front() == 'A' && v.bytes.back() == 'P');
    assert(f.string_array_reads == 1 && f.last_global_array && f.last_element_index == 1);
}
void TestOutOfRangeStopsBeforeArrayRead() {
    Fake f;
    f.local_number = 3U;
    auto a = MakeAccess(&f);
    ScmParameterOperand op;
    op.type = ScmParameterType::kGlobalNumberArray;
    op.array_size = 3U;
    op.array_element_type = ScmArrayElementType::kInteger;
    ScmParameterValue v;
    v.scalar_bits = 0xDEADBEEFU;
    assert(ResolveScmParameterOperand(&op, &a, &v) == ScmParameterResolveStatus::kArrayIndexOutOfRange);
    assert(f.number_array_reads == 0 && v.scalar_bits == 0xDEADBEEFU);
}
void TestFailuresAreTransactional() {
    Fake f;
    f.variable_ok = false;
    auto a = MakeAccess(&f);
    ScmParameterOperand op;
    op.type = ScmParameterType::kGlobalNumberVariable;
    op.variable_index = 9U;
    ScmParameterValue v;
    v.scalar_bits = 0xCAFEBABEU;
    assert(ResolveScmParameterOperand(&op, &a, &v) == ScmParameterResolveStatus::kVariableReadFailed);
    assert(v.scalar_bits == 0xCAFEBABEU);
    a.read_number_variable = nullptr;
    assert(ResolveScmParameterOperand(&op, &a, &v) == ScmParameterResolveStatus::kMissingCallback);
}
void TestInvalidOperands() {
    ScmParameterOperand op;
    op.type = ScmParameterType::kEndOfArguments;
    ScmParameterValue v;
    assert(ResolveScmParameterOperand(&op, nullptr, &v) == ScmParameterResolveStatus::kUnsupportedOperand);
    assert(ResolveScmParameterOperand(nullptr, nullptr, &v) == ScmParameterResolveStatus::kInvalidArgument);
    assert(ResolveScmParameterOperand(&op, nullptr, nullptr) == ScmParameterResolveStatus::kInvalidArgument);
}
}  // namespace

int main() {
    TestDecodeThenResolveEndToEnd();
    TestStaticValueWithoutAdapter();
    TestGlobalAndLocalVariables();
    TestStringVariable();
    TestFloatNumberArray();
    TestLongStringArray();
    TestOutOfRangeStopsBeforeArrayRead();
    TestFailuresAreTransactional();
    TestInvalidOperands();
}
