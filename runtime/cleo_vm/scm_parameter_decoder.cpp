#include "scm_parameter_decoder.h"

#include <utility>

namespace cleomod {
namespace scm_vm {
namespace {

ScmParameterDecodeStatus ToDecodeStatus(BytecodeReadStatus status) {
    switch (status) {
        case BytecodeReadStatus::kOk:
            return ScmParameterDecodeStatus::kOk;
        case BytecodeReadStatus::kInvalidCursor:
            return ScmParameterDecodeStatus::kInvalidCursor;
        case BytecodeReadStatus::kInvalidOutput:
            return ScmParameterDecodeStatus::kInvalidOutput;
        case BytecodeReadStatus::kOutOfBounds:
            return ScmParameterDecodeStatus::kOutOfBounds;
        case BytecodeReadStatus::kUnexpectedMarker:
        case BytecodeReadStatus::kMissingTerminator:
            return ScmParameterDecodeStatus::kUnknownType;
    }
    return ScmParameterDecodeStatus::kUnknownType;
}

bool IsVariableType(ScmParameterType type) {
    switch (type) {
        case ScmParameterType::kGlobalNumberVariable:
        case ScmParameterType::kLocalNumberVariable:
        case ScmParameterType::kGlobalShortStringVariable:
        case ScmParameterType::kLocalShortStringVariable:
        case ScmParameterType::kGlobalLongStringVariable:
        case ScmParameterType::kLocalLongStringVariable:
            return true;
        default:
            return false;
    }
}

bool IsArrayType(ScmParameterType type) {
    switch (type) {
        case ScmParameterType::kGlobalNumberArray:
        case ScmParameterType::kLocalNumberArray:
        case ScmParameterType::kGlobalShortStringArray:
        case ScmParameterType::kLocalShortStringArray:
        case ScmParameterType::kGlobalLongStringArray:
        case ScmParameterType::kLocalLongStringArray:
            return true;
        default:
            return false;
    }
}

bool IsCompatibleArrayElementType(
    ScmParameterType parameter_type,
    ScmArrayElementType element_type) {
    switch (parameter_type) {
        case ScmParameterType::kGlobalNumberArray:
        case ScmParameterType::kLocalNumberArray:
            // Number arrays can store integer or float bit patterns.
            return element_type == ScmArrayElementType::kInteger ||
                   element_type == ScmArrayElementType::kFloat;
        case ScmParameterType::kGlobalShortStringArray:
        case ScmParameterType::kLocalShortStringArray:
            return element_type == ScmArrayElementType::kShortString;
        case ScmParameterType::kGlobalLongStringArray:
        case ScmParameterType::kLocalLongStringArray:
            return element_type == ScmArrayElementType::kLongString;
        default:
            return false;
    }
}

ScmParameterDecodeStatus ReadArrayDescriptor(
    BytecodeCursor* cursor,
    ScmParameterType type,
    ScmParameterOperand* output) {
    uint16_t array_base = 0;
    uint16_t index_variable = 0;
    uint8_t array_size = 0;
    uint8_t flags = 0;

    BytecodeReadStatus status = cursor->ReadU16(&array_base);
    if (status != BytecodeReadStatus::kOk) return ToDecodeStatus(status);
    status = cursor->ReadU16(&index_variable);
    if (status != BytecodeReadStatus::kOk) return ToDecodeStatus(status);
    status = cursor->ReadU8(&array_size);
    if (status != BytecodeReadStatus::kOk) return ToDecodeStatus(status);
    status = cursor->ReadU8(&flags);
    if (status != BytecodeReadStatus::kOk) return ToDecodeStatus(status);

    // ArrayAccess stores ElementType in bits 0..6 and the global-index flag
    // in bit 7 of the final byte. Its encoded width is exactly six bytes.
    const uint8_t element_tag = static_cast<uint8_t>(flags & 0x7FU);
    if (element_tag > static_cast<uint8_t>(ScmArrayElementType::kLongString)) {
        return ScmParameterDecodeStatus::kInvalidArrayDescriptor;
    }

    const auto element_type = static_cast<ScmArrayElementType>(element_tag);
    if (!IsCompatibleArrayElementType(type, element_type)) {
        return ScmParameterDecodeStatus::kInvalidArrayDescriptor;
    }

    output->array_base = array_base;
    output->array_index_variable = index_variable;
    output->array_size = array_size;
    output->array_element_type = element_type;
    output->array_index_is_global = (flags & 0x80U) != 0;
    return ScmParameterDecodeStatus::kOk;
}

ScmParameterDecodeStatus ReadLiteralBytes(
    BytecodeCursor* cursor,
    std::size_t count,
    ScmParameterOperand* output) {
    output->literal_bytes.resize(count);
    const BytecodeReadStatus status =
        cursor->ReadBytes(output->literal_bytes.data(), count);
    if (status != BytecodeReadStatus::kOk) {
        output->literal_bytes.clear();
        return ToDecodeStatus(status);
    }
    return ScmParameterDecodeStatus::kOk;
}

}  // namespace

ScmParameterDecodeStatus ReadScmParameterOperand(
    BytecodeCursor* cursor,
    ScmParameterOperand* output,
    bool allow_end_of_arguments) {
    if (cursor == nullptr || !cursor->valid()) {
        return ScmParameterDecodeStatus::kInvalidCursor;
    }
    if (output == nullptr) return ScmParameterDecodeStatus::kInvalidOutput;

    // Decode against a copy so malformed operands never consume bytecode.
    BytecodeCursor candidate = *cursor;
    ScmParameterOperand decoded;
    decoded.bytecode_begin = candidate.position();

    uint8_t raw_type = 0;
    BytecodeReadStatus read_status = candidate.ReadU8(&raw_type);
    if (read_status != BytecodeReadStatus::kOk) {
        return ToDecodeStatus(read_status);
    }
    if (raw_type > static_cast<uint8_t>(ScmParameterType::kLocalLongStringArray)) {
        return ScmParameterDecodeStatus::kUnknownType;
    }

    decoded.type = static_cast<ScmParameterType>(raw_type);
    if (decoded.type == ScmParameterType::kEndOfArguments) {
        if (!allow_end_of_arguments) {
            return ScmParameterDecodeStatus::kUnexpectedTerminator;
        }
    } else if (decoded.type == ScmParameterType::kStaticInt32 ||
               decoded.type == ScmParameterType::kStaticFloat) {
        read_status = candidate.ReadU32(&decoded.immediate_bits);
        if (read_status != BytecodeReadStatus::kOk) {
            return ToDecodeStatus(read_status);
        }
    } else if (decoded.type == ScmParameterType::kStaticInt8) {
        uint8_t value = 0;
        read_status = candidate.ReadU8(&value);
        if (read_status != BytecodeReadStatus::kOk) {
            return ToDecodeStatus(read_status);
        }
        decoded.immediate_bits = value;
    } else if (decoded.type == ScmParameterType::kStaticInt16) {
        uint16_t value = 0;
        read_status = candidate.ReadU16(&value);
        if (read_status != BytecodeReadStatus::kOk) {
            return ToDecodeStatus(read_status);
        }
        decoded.immediate_bits = value;
    } else if (IsVariableType(decoded.type)) {
        read_status = candidate.ReadU16(&decoded.variable_index);
        if (read_status != BytecodeReadStatus::kOk) {
            return ToDecodeStatus(read_status);
        }
    } else if (IsArrayType(decoded.type)) {
        const ScmParameterDecodeStatus status =
            ReadArrayDescriptor(&candidate, decoded.type, &decoded);
        if (status != ScmParameterDecodeStatus::kOk) return status;
    } else if (decoded.type == ScmParameterType::kStaticShortString) {
        const ScmParameterDecodeStatus status =
            ReadLiteralBytes(&candidate, 8U, &decoded);
        if (status != ScmParameterDecodeStatus::kOk) return status;
    } else if (decoded.type == ScmParameterType::kStaticLongString) {
        const ScmParameterDecodeStatus status =
            ReadLiteralBytes(&candidate, 16U, &decoded);
        if (status != ScmParameterDecodeStatus::kOk) return status;
    } else if (decoded.type == ScmParameterType::kStaticPascalString) {
        uint8_t encoded_length = 0;
        read_status = candidate.ReadU8(&encoded_length);
        if (read_status != BytecodeReadStatus::kOk) {
            return ToDecodeStatus(read_status);
        }

        // The legacy SA reader sign-extends this byte; positive lengths are
        // therefore limited to 0..127.
        if (encoded_length > 0x7FU) {
            return ScmParameterDecodeStatus::kInvalidPascalStringLength;
        }
        const ScmParameterDecodeStatus status =
            ReadLiteralBytes(&candidate, encoded_length, &decoded);
        if (status != ScmParameterDecodeStatus::kOk) return status;
    } else {
        return ScmParameterDecodeStatus::kUnknownType;
    }

    decoded.bytecode_end = candidate.position();
    *cursor = candidate;
    *output = std::move(decoded);
    return ScmParameterDecodeStatus::kOk;
}

}  // namespace scm_vm
}  // namespace cleomod
