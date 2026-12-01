#include "../runtime/cleo_vm/scm_parameter_decoder.h"

#include <cassert>
#include <cstdint>
#include <vector>

namespace {

using cleomod::scm_vm::BytecodeCursor;
using cleomod::scm_vm::ScmArrayElementType;
using cleomod::scm_vm::ScmParameterDecodeStatus;
using cleomod::scm_vm::ScmParameterOperand;
using cleomod::scm_vm::ScmParameterType;
using cleomod::scm_vm::ReadScmParameterOperand;

void TestStaticScalarsAndVariables() {
    const uint8_t bytes[] = {
        1, 0x78, 0x56, 0x34, 0x12,  // static int32
        4, 0xFE,                    // static int8
        5, 0x34, 0x12,              // static int16
        6, 0x00, 0x00, 0x80, 0x3F,  // static float 1.0f
        2, 0xCD, 0xAB,              // global variable
        3, 0x34, 0x12,              // local variable
        0
    };
    BytecodeCursor cursor(bytes, sizeof(bytes));
    ScmParameterOperand operand;

    assert(ReadScmParameterOperand(&cursor, &operand) ==
           ScmParameterDecodeStatus::kOk);
    assert(operand.type == ScmParameterType::kStaticInt32);
    assert(operand.immediate_bits == 0x12345678U);
    assert(operand.bytecode_begin == 0U && operand.bytecode_end == 5U);

    assert(ReadScmParameterOperand(&cursor, &operand) ==
           ScmParameterDecodeStatus::kOk);
    assert(operand.type == ScmParameterType::kStaticInt8);
    assert(operand.immediate_bits == 0xFEU);

    assert(ReadScmParameterOperand(&cursor, &operand) ==
           ScmParameterDecodeStatus::kOk);
    assert(operand.type == ScmParameterType::kStaticInt16);
    assert(operand.immediate_bits == 0x1234U);

    assert(ReadScmParameterOperand(&cursor, &operand) ==
           ScmParameterDecodeStatus::kOk);
    assert(operand.type == ScmParameterType::kStaticFloat);
    assert(operand.immediate_bits == 0x3F800000U);

    assert(ReadScmParameterOperand(&cursor, &operand) ==
           ScmParameterDecodeStatus::kOk);
    assert(operand.type == ScmParameterType::kGlobalNumberVariable);
    assert(operand.variable_index == 0xABCDU);

    assert(ReadScmParameterOperand(&cursor, &operand) ==
           ScmParameterDecodeStatus::kOk);
    assert(operand.type == ScmParameterType::kLocalNumberVariable);
    assert(operand.variable_index == 0x1234U);

    assert(ReadScmParameterOperand(&cursor, &operand) ==
           ScmParameterDecodeStatus::kOk);
    assert(operand.type == ScmParameterType::kEndOfArguments);
    assert(cursor.position() == sizeof(bytes));
}

void TestArrayDescriptors() {
    // Six-byte ArrayAccess: base, index-variable location, array size, flags.
    const uint8_t bytes[] = {
        7, 0x34, 0x12, 0x78, 0x56, 10, 0x80,  // global int array, global index
        8, 0x11, 0x11, 0x22, 0x22, 6, 0x01,  // local float number array
        13, 0xCD, 0xAB, 0xEF, 0xBE, 4, 0x02, // local short-string array
        18, 0x01, 0x00, 0x02, 0x00, 8, 0x03  // global long-string array
    };
    BytecodeCursor cursor(bytes, sizeof(bytes));
    ScmParameterOperand operand;

    assert(ReadScmParameterOperand(&cursor, &operand) ==
           ScmParameterDecodeStatus::kOk);
    assert(operand.type == ScmParameterType::kGlobalNumberArray);
    assert(operand.array_base == 0x1234U);
    assert(operand.array_index_variable == 0x5678U);
    assert(operand.array_size == 10U);
    assert(operand.array_element_type == ScmArrayElementType::kInteger);
    assert(operand.array_index_is_global);

    assert(ReadScmParameterOperand(&cursor, &operand) ==
           ScmParameterDecodeStatus::kOk);
    assert(operand.type == ScmParameterType::kLocalNumberArray);
    assert(operand.array_base == 0x1111U);
    assert(operand.array_index_variable == 0x2222U);
    assert(operand.array_element_type == ScmArrayElementType::kFloat);
    assert(!operand.array_index_is_global);

    assert(ReadScmParameterOperand(&cursor, &operand) ==
           ScmParameterDecodeStatus::kOk);
    assert(operand.type == ScmParameterType::kLocalShortStringArray);
    assert(operand.array_base == 0xABCDU);
    assert(operand.array_index_variable == 0xBEEFU);
    assert(operand.array_element_type == ScmArrayElementType::kShortString);
    assert(!operand.array_index_is_global);

    assert(ReadScmParameterOperand(&cursor, &operand) ==
           ScmParameterDecodeStatus::kOk);
    assert(operand.type == ScmParameterType::kGlobalLongStringArray);
    assert(operand.array_element_type == ScmArrayElementType::kLongString);
    assert(!operand.array_index_is_global);
    assert(cursor.position() == sizeof(bytes));
}

void TestLiteralStrings() {
    const uint8_t bytes[] = {
        9, 'A', 'B', 0, 'D', 'E', 'F', 'G', 'H',
        14, 3, 'X', 0, 'Z',
        15, '0','1','2','3','4','5','6','7','8','9','A','B','C','D','E','F'
    };
    BytecodeCursor cursor(bytes, sizeof(bytes));
    ScmParameterOperand operand;

    assert(ReadScmParameterOperand(&cursor, &operand) ==
           ScmParameterDecodeStatus::kOk);
    assert(operand.type == ScmParameterType::kStaticShortString);
    assert(operand.literal_bytes.size() == 8U);
    assert(operand.literal_bytes[2] == 0U);

    assert(ReadScmParameterOperand(&cursor, &operand) ==
           ScmParameterDecodeStatus::kOk);
    assert(operand.type == ScmParameterType::kStaticPascalString);
    assert(operand.literal_bytes.size() == 3U);
    assert(operand.literal_bytes[1] == 0U);

    assert(ReadScmParameterOperand(&cursor, &operand) ==
           ScmParameterDecodeStatus::kOk);
    assert(operand.type == ScmParameterType::kStaticLongString);
    assert(operand.literal_bytes.size() == 16U);
    assert(operand.literal_bytes.back() == 'F');
    assert(cursor.position() == sizeof(bytes));
}

void TestFailureIsTransactional() {
    const uint8_t truncated[] = {1, 0xAA, 0xBB};
    BytecodeCursor cursor(truncated, sizeof(truncated));
    ScmParameterOperand output;
    output.type = ScmParameterType::kStaticFloat;
    output.immediate_bits = 0xDEADBEEFU;

    assert(ReadScmParameterOperand(&cursor, &output) ==
           ScmParameterDecodeStatus::kOutOfBounds);
    assert(cursor.position() == 0U);
    assert(output.type == ScmParameterType::kStaticFloat);
    assert(output.immediate_bits == 0xDEADBEEFU);

    const uint8_t unknown[] = {0xFF, 0, 0, 0};
    BytecodeCursor unknown_cursor(unknown, sizeof(unknown));
    assert(ReadScmParameterOperand(&unknown_cursor, &output) ==
           ScmParameterDecodeStatus::kUnknownType);
    assert(unknown_cursor.position() == 0U);

    const uint8_t invalid_array[] = {7, 0, 0, 0, 0, 1, 2};
    BytecodeCursor array_cursor(invalid_array, sizeof(invalid_array));
    assert(ReadScmParameterOperand(&array_cursor, &output) ==
           ScmParameterDecodeStatus::kInvalidArrayDescriptor);
    assert(array_cursor.position() == 0U);

    const uint8_t invalid_pascal[] = {14, 0x80};
    BytecodeCursor pascal_cursor(invalid_pascal, sizeof(invalid_pascal));
    assert(ReadScmParameterOperand(&pascal_cursor, &output) ==
           ScmParameterDecodeStatus::kInvalidPascalStringLength);
    assert(pascal_cursor.position() == 0U);
}

void TestTerminatorCanBeRejected() {
    const uint8_t bytes[] = {0};
    BytecodeCursor cursor(bytes, sizeof(bytes));
    ScmParameterOperand operand;

    assert(ReadScmParameterOperand(&cursor, &operand, false) ==
           ScmParameterDecodeStatus::kUnexpectedTerminator);
    assert(cursor.position() == 0U);
}

}  // namespace

int main() {
    TestStaticScalarsAndVariables();
    TestArrayDescriptors();
    TestLiteralStrings();
    TestFailureIsTransactional();
    TestTerminatorCanBeRejected();
}
