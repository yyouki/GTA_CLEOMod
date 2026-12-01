#include "scm_parameter_writer.h"

#include <cstring>

namespace cleomod {
namespace scm_vm {
namespace {

bool IsNumberVariable(ScmParameterType type) {
    return type == ScmParameterType::kGlobalNumberVariable ||
           type == ScmParameterType::kLocalNumberVariable;
}

bool IsStringVariable(ScmParameterType type) {
    switch (type) {
        case ScmParameterType::kGlobalShortStringVariable:
        case ScmParameterType::kLocalShortStringVariable:
        case ScmParameterType::kGlobalLongStringVariable:
        case ScmParameterType::kLocalLongStringVariable:
            return true;
        default:
            return false;
    }
}

bool IsGlobalVariable(ScmParameterType type) {
    switch (type) {
        case ScmParameterType::kGlobalNumberVariable:
        case ScmParameterType::kGlobalShortStringVariable:
        case ScmParameterType::kGlobalLongStringVariable:
            return true;
        default:
            return false;
    }
}

std::size_t StringVariableWidth(ScmParameterType type) {
    switch (type) {
        case ScmParameterType::kGlobalShortStringVariable:
        case ScmParameterType::kLocalShortStringVariable:
            return 8U;
        case ScmParameterType::kGlobalLongStringVariable:
        case ScmParameterType::kLocalLongStringVariable:
            return 16U;
        default:
            return 0U;
    }
}

bool IsNumberArray(ScmParameterType type) {
    return type == ScmParameterType::kGlobalNumberArray ||
           type == ScmParameterType::kLocalNumberArray;
}

bool IsStringArray(ScmParameterType type) {
    switch (type) {
        case ScmParameterType::kGlobalShortStringArray:
        case ScmParameterType::kLocalShortStringArray:
        case ScmParameterType::kGlobalLongStringArray:
        case ScmParameterType::kLocalLongStringArray:
            return true;
        default:
            return false;
    }
}

bool IsGlobalArray(ScmParameterType type) {
    switch (type) {
        case ScmParameterType::kGlobalNumberArray:
        case ScmParameterType::kGlobalShortStringArray:
        case ScmParameterType::kGlobalLongStringArray:
            return true;
        default:
            return false;
    }
}

std::size_t StringArrayWidth(ScmArrayElementType type) {
    switch (type) {
        case ScmArrayElementType::kShortString:
            return 8U;
        case ScmArrayElementType::kLongString:
            return 16U;
        default:
            return 0U;
    }
}

bool IsCompatibleArrayElement(
    ScmParameterType parameter_type,
    ScmArrayElementType element_type) {
    if (IsNumberArray(parameter_type)) {
        return element_type == ScmArrayElementType::kInteger ||
               element_type == ScmArrayElementType::kFloat;
    }
    if (parameter_type == ScmParameterType::kGlobalShortStringArray ||
        parameter_type == ScmParameterType::kLocalShortStringArray) {
        return element_type == ScmArrayElementType::kShortString;
    }
    if (parameter_type == ScmParameterType::kGlobalLongStringArray ||
        parameter_type == ScmParameterType::kLocalLongStringArray) {
        return element_type == ScmArrayElementType::kLongString;
    }
    return false;
}

int32_t DecodeSignedIndex(uint32_t raw_bits) {
    int32_t index = 0;
    static_assert(sizeof(index) == sizeof(raw_bits),
                  "SCM variable words must be 32 bits.");
    std::memcpy(&index, &raw_bits, sizeof(index));
    return index;
}

}  // namespace

ScmParameterWriteStatus WriteScmParameterOperand(
    const ScmParameterOperand* destination,
    const ScmParameterValue* value,
    const ScmParameterWriteAccess* access) {
    if (destination == nullptr || value == nullptr || access == nullptr) {
        return ScmParameterWriteStatus::kInvalidArgument;
    }

    if (IsNumberVariable(destination->type)) {
        if (value->kind != ScmParameterValueKind::kScalar32) {
            return ScmParameterWriteStatus::kValueKindMismatch;
        }
        if (access->write_number_variable == nullptr) {
            return ScmParameterWriteStatus::kMissingCallback;
        }
        if (!access->write_number_variable(
                access->context, IsGlobalVariable(destination->type),
                destination->variable_index, value->scalar_bits)) {
            return ScmParameterWriteStatus::kVariableWriteFailed;
        }
        return ScmParameterWriteStatus::kOk;
    }

    if (IsStringVariable(destination->type)) {
        if (value->kind != ScmParameterValueKind::kByteString) {
            return ScmParameterWriteStatus::kValueKindMismatch;
        }
        const std::size_t width = StringVariableWidth(destination->type);
        if (width == 0U) {
            return ScmParameterWriteStatus::kUnsupportedDestination;
        }
        if (value->bytes.size() != width) {
            return ScmParameterWriteStatus::kInvalidStringWidth;
        }
        if (access->write_string_variable == nullptr) {
            return ScmParameterWriteStatus::kMissingCallback;
        }
        if (!access->write_string_variable(
                access->context, IsGlobalVariable(destination->type),
                destination->variable_index, value->bytes.data(), width)) {
            return ScmParameterWriteStatus::kVariableWriteFailed;
        }
        return ScmParameterWriteStatus::kOk;
    }

    if (!IsNumberArray(destination->type) &&
        !IsStringArray(destination->type)) {
        return ScmParameterWriteStatus::kUnsupportedDestination;
    }
    if (!IsCompatibleArrayElement(
            destination->type, destination->array_element_type)) {
        return ScmParameterWriteStatus::kUnsupportedDestination;
    }
    if (access->read_number_variable == nullptr) {
        return ScmParameterWriteStatus::kMissingCallback;
    }

    uint32_t raw_index = 0;
    if (!access->read_number_variable(
            access->context, destination->array_index_is_global,
            destination->array_index_variable, &raw_index)) {
        return ScmParameterWriteStatus::kArrayIndexReadFailed;
    }
    const int32_t index = DecodeSignedIndex(raw_index);
    if (index < 0 ||
        static_cast<uint32_t>(index) >= destination->array_size) {
        return ScmParameterWriteStatus::kArrayIndexOutOfRange;
    }

    const bool global_array = IsGlobalArray(destination->type);
    if (IsNumberArray(destination->type)) {
        if (value->kind != ScmParameterValueKind::kScalar32) {
            return ScmParameterWriteStatus::kValueKindMismatch;
        }
        if (access->write_number_array == nullptr) {
            return ScmParameterWriteStatus::kMissingCallback;
        }
        if (!access->write_number_array(
                access->context, global_array, destination->array_base,
                index, value->scalar_bits)) {
            return ScmParameterWriteStatus::kArrayElementWriteFailed;
        }
        return ScmParameterWriteStatus::kOk;
    }

    if (value->kind != ScmParameterValueKind::kByteString) {
        return ScmParameterWriteStatus::kValueKindMismatch;
    }
    const std::size_t width =
        StringArrayWidth(destination->array_element_type);
    if (width == 0U) {
        return ScmParameterWriteStatus::kUnsupportedDestination;
    }
    if (value->bytes.size() != width) {
        return ScmParameterWriteStatus::kInvalidStringWidth;
    }
    if (access->write_string_array == nullptr) {
        return ScmParameterWriteStatus::kMissingCallback;
    }
    if (!access->write_string_array(
            access->context, global_array, destination->array_base, index,
            destination->array_element_type, value->bytes.data(), width)) {
        return ScmParameterWriteStatus::kArrayElementWriteFailed;
    }
    return ScmParameterWriteStatus::kOk;
}

}  // namespace scm_vm
}  // namespace cleomod
