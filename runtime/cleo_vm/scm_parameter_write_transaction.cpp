#include "scm_parameter_write_transaction.h"

namespace cleomod {
namespace scm_vm {
namespace {

bool IsNumberVariable(ScmParameterType type) {
    return type == ScmParameterType::kGlobalNumberVariable ||
           type == ScmParameterType::kLocalNumberVariable;
}

bool IsStringVariable(ScmParameterType type) {
    return type == ScmParameterType::kGlobalShortStringVariable ||
           type == ScmParameterType::kLocalShortStringVariable ||
           type == ScmParameterType::kGlobalLongStringVariable ||
           type == ScmParameterType::kLocalLongStringVariable;
}

bool IsNumberArray(ScmParameterType type) {
    return type == ScmParameterType::kGlobalNumberArray ||
           type == ScmParameterType::kLocalNumberArray;
}

bool IsShortStringArray(ScmParameterType type) {
    return type == ScmParameterType::kGlobalShortStringArray ||
           type == ScmParameterType::kLocalShortStringArray;
}

bool IsLongStringArray(ScmParameterType type) {
    return type == ScmParameterType::kGlobalLongStringArray ||
           type == ScmParameterType::kLocalLongStringArray;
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

ScmParameterBatchWriteStatus ValidateOutput(
    const ScmParameterOperand& destination,
    const ScmParameterValue& value) {
    if (IsNumberVariable(destination.type)) {
        return value.kind == ScmParameterValueKind::kScalar32
            ? ScmParameterBatchWriteStatus::kOk
            : ScmParameterBatchWriteStatus::kValueKindMismatch;
    }

    if (IsStringVariable(destination.type)) {
        if (value.kind != ScmParameterValueKind::kByteString) {
            return ScmParameterBatchWriteStatus::kValueKindMismatch;
        }
        return value.bytes.size() == StringVariableWidth(destination.type)
            ? ScmParameterBatchWriteStatus::kOk
            : ScmParameterBatchWriteStatus::kInvalidStringWidth;
    }

    if (IsNumberArray(destination.type)) {
        if (destination.array_size == 0U ||
            (destination.array_element_type != ScmArrayElementType::kInteger &&
             destination.array_element_type != ScmArrayElementType::kFloat)) {
            return ScmParameterBatchWriteStatus::kInvalidArrayDescriptor;
        }
        return value.kind == ScmParameterValueKind::kScalar32
            ? ScmParameterBatchWriteStatus::kOk
            : ScmParameterBatchWriteStatus::kValueKindMismatch;
    }

    if (IsShortStringArray(destination.type) ||
        IsLongStringArray(destination.type)) {
        const ScmArrayElementType expected = IsShortStringArray(destination.type)
            ? ScmArrayElementType::kShortString
            : ScmArrayElementType::kLongString;
        const std::size_t width = IsShortStringArray(destination.type) ? 8U : 16U;
        if (destination.array_size == 0U ||
            destination.array_element_type != expected) {
            return ScmParameterBatchWriteStatus::kInvalidArrayDescriptor;
        }
        if (value.kind != ScmParameterValueKind::kByteString) {
            return ScmParameterBatchWriteStatus::kValueKindMismatch;
        }
        return value.bytes.size() == width
            ? ScmParameterBatchWriteStatus::kOk
            : ScmParameterBatchWriteStatus::kInvalidStringWidth;
    }

    return ScmParameterBatchWriteStatus::kInvalidDestination;
}

}  // namespace

ScmParameterBatchWriteStatus WriteScmParameterOutputsTransactional(
    const ScmCollectedParameter* parameters,
    std::size_t parameter_count,
    const ScmParameterValue* output_values,
    std::size_t output_value_count,
    const ScmParameterWriteTransactionAccess* access) {
    if ((parameter_count != 0U && parameters == nullptr) ||
        (output_value_count != 0U && output_values == nullptr)) {
        return ScmParameterBatchWriteStatus::kInvalidArgument;
    }

    std::size_t output_count = 0U;
    for (std::size_t i = 0U; i < parameter_count; ++i) {
        if (parameters[i].role == ScmParameterRole::kOutput) {
            ++output_count;
        } else if (parameters[i].role != ScmParameterRole::kInput) {
            return ScmParameterBatchWriteStatus::kInvalidArgument;
        }
    }
    if (output_count != output_value_count) {
        return ScmParameterBatchWriteStatus::kOutputCountMismatch;
    }
    if (output_count == 0U) {
        return ScmParameterBatchWriteStatus::kOk;
    }
    if (access == nullptr || access->begin == nullptr ||
        access->stage == nullptr || access->commit == nullptr ||
        access->rollback == nullptr) {
        return ScmParameterBatchWriteStatus::kMissingCallback;
    }

    // Validate the complete batch before opening a transaction.
    std::size_t value_index = 0U;
    for (std::size_t i = 0U; i < parameter_count; ++i) {
        if (parameters[i].role != ScmParameterRole::kOutput) {
            continue;
        }
        const ScmParameterBatchWriteStatus status =
            ValidateOutput(parameters[i].operand, output_values[value_index]);
        if (status != ScmParameterBatchWriteStatus::kOk) {
            return status;
        }
        ++value_index;
    }

    if (!access->begin(access->context)) {
        access->rollback(access->context);
        return ScmParameterBatchWriteStatus::kBeginFailed;
    }

    value_index = 0U;
    for (std::size_t i = 0U; i < parameter_count; ++i) {
        if (parameters[i].role != ScmParameterRole::kOutput) {
            continue;
        }
        if (!access->stage(
                access->context, &parameters[i].operand,
                &output_values[value_index])) {
            access->rollback(access->context);
            return ScmParameterBatchWriteStatus::kStageFailed;
        }
        ++value_index;
    }

    if (!access->commit(access->context)) {
        access->rollback(access->context);
        return ScmParameterBatchWriteStatus::kCommitFailed;
    }
    return ScmParameterBatchWriteStatus::kOk;
}

}  // namespace scm_vm
}  // namespace cleomod
