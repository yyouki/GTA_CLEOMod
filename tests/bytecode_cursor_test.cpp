#include "../runtime/cleo_vm/bytecode_cursor.h"

#include <cassert>
#include <cstdint>
#include <string>
#include <vector>

namespace {

using cleomod::scm_vm::BytecodeCursor;
using cleomod::scm_vm::BytecodeReadStatus;

void TestLittleEndianScalars() {
    const uint8_t bytes[] = {0xAB, 0x34, 0x12, 0x78, 0x56, 0x34, 0x12,
                             0xEF, 0xCD, 0xAB, 0x89};
    BytecodeCursor cursor(bytes, sizeof(bytes));

    uint8_t u8 = 0;
    uint16_t u16 = 0;
    uint32_t u32 = 0;
    int32_t i32 = 0;

    assert(cursor.ReadU8(&u8) == BytecodeReadStatus::kOk);
    assert(u8 == 0xABU);
    assert(cursor.ReadU16(&u16) == BytecodeReadStatus::kOk);
    assert(u16 == 0x1234U);
    assert(cursor.ReadU32(&u32) == BytecodeReadStatus::kOk);
    assert(u32 == 0x12345678U);
    assert(cursor.ReadI32(&i32) == BytecodeReadStatus::kOk);
    assert(i32 == static_cast<int32_t>(0x89ABCDEFU));
    assert(cursor.position() == sizeof(bytes));
    assert(cursor.remaining() == 0U);
}

void TestFixedEightByteString() {
    const uint8_t bytes[] = {'C', 'L', 'E', 'O', '4', 0, 0, 0, 0xAA};
    BytecodeCursor cursor(bytes, sizeof(bytes));
    std::string value = "unchanged";

    assert(cursor.ReadFixed8String(&value) == BytecodeReadStatus::kOk);
    assert(value == "CLEO4");
    assert(cursor.position() == 8U);

    const uint8_t no_terminator[] = {'1','2','3','4','5','6','7','8'};
    BytecodeCursor invalid(no_terminator, sizeof(no_terminator));
    value = "keep";
    assert(invalid.ReadFixed8String(&value) ==
           BytecodeReadStatus::kMissingTerminator);
    assert(value == "keep");
    assert(invalid.position() == 0U);
}

void TestVcsMarkedShortString() {
    const uint8_t bytes[] = {0x0A, 'C', 'L', 'E', 'O', 0, 0x55};
    BytecodeCursor cursor(bytes, sizeof(bytes));
    std::string value;

    assert(cursor.ReadMarkedShortString(0x0A, &value) ==
           BytecodeReadStatus::kOk);
    assert(value == "CLEO");
    assert(cursor.position() == 6U);

    BytecodeCursor wrong_marker(bytes, sizeof(bytes));
    value = "unchanged";
    assert(wrong_marker.ReadMarkedShortString(0x0B, &value) ==
           BytecodeReadStatus::kUnexpectedMarker);
    assert(wrong_marker.position() == 0U);
    assert(value == "unchanged");

    const uint8_t missing_nul[] = {0x0A, 'A', 'B', 'C'};
    BytecodeCursor unterminated(missing_nul, sizeof(missing_nul));
    assert(unterminated.ReadMarkedShortString(0x0A, &value) ==
           BytecodeReadStatus::kMissingTerminator);
    assert(unterminated.position() == 0U);
}

void TestLengthPrefixedStrings() {
    const uint8_t bytes[] = {0x0E, 5, 'A', 0, 'B', 'C', 'D',
                             0x6B, 3, 'X', 'Y', 'Z'};
    BytecodeCursor cursor(bytes, sizeof(bytes));
    std::string value;

    assert(cursor.ReadLengthPrefixedString(0x0E, &value) ==
           BytecodeReadStatus::kOk);
    assert(value.size() == 5U);
    assert(value[0] == 'A' && value[1] == 0 && value[2] == 'B');
    assert(cursor.position() == 7U);

    assert(cursor.ReadLengthPrefixedString(0x6B, &value) ==
           BytecodeReadStatus::kOk);
    assert(value == "XYZ");
    assert(cursor.position() == sizeof(bytes));
}

void TestTruncatedLengthPrefixedStringDoesNotAdvance() {
    const uint8_t bytes[] = {0x0E, 5, 'A', 'B'};
    BytecodeCursor cursor(bytes, sizeof(bytes));
    std::string value = "original";

    assert(cursor.ReadLengthPrefixedString(0x0E, &value) ==
           BytecodeReadStatus::kOutOfBounds);
    assert(value == "original");
    assert(cursor.position() == 0U);
}

void TestInvalidCursorAndOutput() {
    const uint8_t bytes[] = {1, 2, 3};
    BytecodeCursor invalid(nullptr, 3U);
    BytecodeCursor invalid_offset(bytes, sizeof(bytes), 4U);
    BytecodeCursor cursor(bytes, sizeof(bytes));

    uint32_t value = 0;
    assert(!invalid.valid());
    assert(invalid.ReadU32(&value) == BytecodeReadStatus::kInvalidCursor);
    assert(!invalid_offset.valid());
    assert(invalid_offset.ReadU8(reinterpret_cast<uint8_t*>(&value)) ==
           BytecodeReadStatus::kInvalidCursor);
    assert(cursor.ReadU32(&value) == BytecodeReadStatus::kOutOfBounds);
    assert(cursor.ReadU8(nullptr) == BytecodeReadStatus::kInvalidOutput);
    assert(cursor.position() == 0U);
}

void TestUnalignedInputBase() {
    const uint8_t raw[] = {0xFF, 0x34, 0x12, 0x00, 0x00};
    BytecodeCursor cursor(raw + 1U, 4U);
    uint16_t value = 0;
    assert(cursor.ReadU16(&value) == BytecodeReadStatus::kOk);
    assert(value == 0x1234U);
}

}  // namespace

int main() {
    TestLittleEndianScalars();
    TestFixedEightByteString();
    TestVcsMarkedShortString();
    TestLengthPrefixedStrings();
    TestTruncatedLengthPrefixedStringDoesNotAdvance();
    TestInvalidCursorAndOutput();
    TestUnalignedInputBase();
}
