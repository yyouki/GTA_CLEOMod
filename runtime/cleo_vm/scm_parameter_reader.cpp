#include "scm_parameter_reader.h"
#include <cstring>
#include <utility>

namespace cleomod {
namespace scm_vm {
namespace {

bool IsNumberVariable(ScmParameterType t) {
    return t == ScmParameterType::kGlobalNumberVariable ||
           t == ScmParameterType::kLocalNumberVariable;
}
bool IsStringVariable(ScmParameterType t) {
    return t == ScmParameterType::kGlobalShortStringVariable ||
           t == ScmParameterType::kLocalShortStringVariable ||
           t == ScmParameterType::kGlobalLongStringVariable ||
           t == ScmParameterType::kLocalLongStringVariable;
}
bool IsGlobalVariable(ScmParameterType t) {
    return t == ScmParameterType::kGlobalNumberVariable ||
           t == ScmParameterType::kGlobalShortStringVariable ||
           t == ScmParameterType::kGlobalLongStringVariable;
}
std::size_t StringVariableWidth(ScmParameterType t) {
    switch (t) {
        case ScmParameterType::kGlobalShortStringVariable:
        case ScmParameterType::kLocalShortStringVariable: return 8U;
        case ScmParameterType::kGlobalLongStringVariable:
        case ScmParameterType::kLocalLongStringVariable: return 16U;
        default: return 0U;
    }
}
bool IsNumberArray(ScmParameterType t) {
    return t == ScmParameterType::kGlobalNumberArray ||
           t == ScmParameterType::kLocalNumberArray;
}
bool IsStringArray(ScmParameterType t) {
    return t == ScmParameterType::kGlobalShortStringArray ||
           t == ScmParameterType::kLocalShortStringArray ||
           t == ScmParameterType::kGlobalLongStringArray ||
           t == ScmParameterType::kLocalLongStringArray;
}
bool IsGlobalArray(ScmParameterType t) {
    return t == ScmParameterType::kGlobalNumberArray ||
           t == ScmParameterType::kGlobalShortStringArray ||
           t == ScmParameterType::kGlobalLongStringArray;
}
std::size_t StringArrayWidth(ScmArrayElementType t) {
    switch (t) {
        case ScmArrayElementType::kShortString: return 8U;
        case ScmArrayElementType::kLongString: return 16U;
        default: return 0U;
    }
}
bool IsCompatibleArrayElement(ScmParameterType t, ScmArrayElementType e) {
    if (IsNumberArray(t)) {
        return e == ScmArrayElementType::kInteger ||
               e == ScmArrayElementType::kFloat;
    }
    if (t == ScmParameterType::kGlobalShortStringArray ||
        t == ScmParameterType::kLocalShortStringArray) {
        return e == ScmArrayElementType::kShortString;
    }
    if (t == ScmParameterType::kGlobalLongStringArray ||
        t == ScmParameterType::kLocalLongStringArray) {
        return e == ScmArrayElementType::kLongString;
    }
    return false;
}
int32_t DecodeSignedIndex(uint32_t bits) {
    int32_t value = 0;
    static_assert(sizeof(value) == sizeof(bits), "SCM words are 32-bit.");
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

}  // namespace

ScmParameterResolveStatus ResolveScmParameterOperand(
    const ScmParameterOperand* operand,
    const ScmParameterReadAccess* access,
    ScmParameterValue* output) {
    if (operand == nullptr || output == nullptr) {
        return ScmParameterResolveStatus::kInvalidArgument;
    }

    ScmParameterValue value;
    value.source_type = operand->type;
    switch (operand->type) {
        case ScmParameterType::kStaticInt32:
        case ScmParameterType::kStaticInt8:
        case ScmParameterType::kStaticInt16:
        case ScmParameterType::kStaticFloat:
            value.kind = ScmParameterValueKind::kScalar32;
            value.scalar_bits = operand->immediate_bits;
            *output = std::move(value);
            return ScmParameterResolveStatus::kOk;
        case ScmParameterType::kStaticShortString:
        case ScmParameterType::kStaticLongString:
        case ScmParameterType::kStaticPascalString:
            value.kind = ScmParameterValueKind::kByteString;
            value.bytes = operand->literal_bytes;
            *output = std::move(value);
            return ScmParameterResolveStatus::kOk;
        case ScmParameterType::kEndOfArguments:
            return ScmParameterResolveStatus::kUnsupportedOperand;
        default:
            break;
    }
    if (access == nullptr) return ScmParameterResolveStatus::kMissingCallback;

    if (IsNumberVariable(operand->type)) {
        if (access->read_number_variable == nullptr) {
            return ScmParameterResolveStatus::kMissingCallback;
        }
        value.kind = ScmParameterValueKind::kScalar32;
        if (!access->read_number_variable(
                access->context, IsGlobalVariable(operand->type),
                operand->variable_index, &value.scalar_bits)) {
            return ScmParameterResolveStatus::kVariableReadFailed;
        }
        *output = std::move(value);
        return ScmParameterResolveStatus::kOk;
    }

    if (IsStringVariable(operand->type)) {
        if (access->read_string_variable == nullptr) {
            return ScmParameterResolveStatus::kMissingCallback;
        }
        const std::size_t width = StringVariableWidth(operand->type);
        if (width == 0U) return ScmParameterResolveStatus::kUnsupportedOperand;
        value.kind = ScmParameterValueKind::kByteString;
        value.bytes.resize(width);
        if (!access->read_string_variable(
                access->context, IsGlobalVariable(operand->type),
                operand->variable_index, value.bytes.data(), width)) {
            return ScmParameterResolveStatus::kVariableReadFailed;
        }
        *output = std::move(value);
        return ScmParameterResolveStatus::kOk;
    }

    if (!IsNumberArray(operand->type) && !IsStringArray(operand->type)) {
        return ScmParameterResolveStatus::kUnsupportedOperand;
    }
    if (!IsCompatibleArrayElement(
            operand->type, operand->array_element_type)) {
        return ScmParameterResolveStatus::kUnsupportedOperand;
    }
    if (access->read_number_variable == nullptr) {
        return ScmParameterResolveStatus::kMissingCallback;
    }

    uint32_t raw_index = 0;
    if (!access->read_number_variable(
            access->context, operand->array_index_is_global,
            operand->array_index_variable, &raw_index)) {
        return ScmParameterResolveStatus::kArrayIndexReadFailed;
    }
    const int32_t index = DecodeSignedIndex(raw_index);
    if (index < 0 || static_cast<uint32_t>(index) >= operand->array_size) {
        return ScmParameterResolveStatus::kArrayIndexOutOfRange;
    }

    const bool global_array = IsGlobalArray(operand->type);
    if (IsNumberArray(operand->type)) {
        if (access->read_number_array == nullptr) {
            return ScmParameterResolveStatus::kMissingCallback;
        }
        value.kind = ScmParameterValueKind::kScalar32;
        if (!access->read_number_array(
                access->context, global_array, operand->array_base,
                index, &value.scalar_bits)) {
            return ScmParameterResolveStatus::kArrayElementReadFailed;
        }
    } else {
        if (access->read_string_array == nullptr) {
            return ScmParameterResolveStatus::kMissingCallback;
        }
        const std::size_t width = StringArrayWidth(operand->array_element_type);
        if (width == 0U) return ScmParameterResolveStatus::kUnsupportedOperand;
        value.kind = ScmParameterValueKind::kByteString;
        value.bytes.resize(width);
        if (!access->read_string_array(
                access->context, global_array, operand->array_base, index,
                operand->array_element_type, value.bytes.data(), width)) {
            return ScmParameterResolveStatus::kArrayElementReadFailed;
        }
    }

    *output = std::move(value);
    return ScmParameterResolveStatus::kOk;
}

}  // namespace scm_vm
}  // namespace cleomod
