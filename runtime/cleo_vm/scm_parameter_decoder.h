#pragma once

#include "bytecode_cursor.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cleomod {
namespace scm_vm {

// These values match the GTA SA eScriptParameterType bytecode tags.
enum class ScmParameterType : uint8_t {
    kEndOfArguments = 0,
    kStaticInt32 = 1,
    kGlobalNumberVariable = 2,
    kLocalNumberVariable = 3,
    kStaticInt8 = 4,
    kStaticInt16 = 5,
    kStaticFloat = 6,
    kGlobalNumberArray = 7,
    kLocalNumberArray = 8,
    kStaticShortString = 9,
    kGlobalShortStringVariable = 10,
    kLocalShortStringVariable = 11,
    kGlobalShortStringArray = 12,
    kLocalShortStringArray = 13,
    kStaticPascalString = 14,
    kStaticLongString = 15,
    kGlobalLongStringVariable = 16,
    kLocalLongStringVariable = 17,
    kGlobalLongStringArray = 18,
    kLocalLongStringArray = 19
};

enum class ScmArrayElementType : uint8_t {
    kInteger = 0,
    kFloat = 1,
    kShortString = 2,
    kLongString = 3
};

enum class ScmParameterDecodeStatus : uint8_t {
    kOk,
    kInvalidCursor,
    kInvalidOutput,
    kOutOfBounds,
    kUnknownType,
    kUnexpectedTerminator,
    kInvalidArrayDescriptor,
    kInvalidPascalStringLength
};

// A decoded operand retains bytecode values, not native addresses. Variable
// and array references must be resolved later by a game-specific VM adapter.
struct ScmParameterOperand {
    ScmParameterType type = ScmParameterType::kEndOfArguments;
    uint32_t immediate_bits = 0;
    uint16_t variable_index = 0;
    uint16_t array_base = 0;
    uint16_t array_index_variable = 0;
    uint8_t array_size = 0;
    ScmArrayElementType array_element_type = ScmArrayElementType::kInteger;
    bool array_index_is_global = false;
    std::vector<uint8_t> literal_bytes;
    std::size_t bytecode_begin = 0;
    std::size_t bytecode_end = 0;
};

// Decodes exactly one SA-style parameter operand. On any failure, neither the
// cursor nor output is modified. A zero terminator is accepted by default.
ScmParameterDecodeStatus ReadScmParameterOperand(
    BytecodeCursor* cursor,
    ScmParameterOperand* output,
    bool allow_end_of_arguments = true);

}  // namespace scm_vm
}  // namespace cleomod
