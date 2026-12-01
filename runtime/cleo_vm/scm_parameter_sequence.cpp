#include "scm_parameter_sequence.h"

#include <utility>

namespace cleomod {
namespace scm_vm {
namespace {

bool IsWritableDestination(ScmParameterType type) {
    switch (type) {
        case ScmParameterType::kGlobalNumberVariable:
        case ScmParameterType::kLocalNumberVariable:
        case ScmParameterType::kGlobalShortStringVariable:
        case ScmParameterType::kLocalShortStringVariable:
        case ScmParameterType::kGlobalLongStringVariable:
        case ScmParameterType::kLocalLongStringVariable:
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

}  // namespace

ScmParameterCollectStatus CollectScmParameterSequence(
    BytecodeCursor* cursor,
    const ScmParameterRole* roles,
    std::size_t role_count,
    const ScmParameterReadAccess* read_access,
    std::vector<ScmCollectedParameter>* output) {
    if (cursor == nullptr || !cursor->valid() || output == nullptr ||
        (role_count != 0U && roles == nullptr)) {
        return ScmParameterCollectStatus::kInvalidArgument;
    }

    BytecodeCursor candidate = *cursor;
    std::vector<ScmCollectedParameter> collected;
    collected.reserve(role_count);

    for (std::size_t i = 0; i < role_count; ++i) {
        ScmCollectedParameter parameter;
        parameter.role = roles[i];

        if (ReadScmParameterOperand(&candidate, &parameter.operand, false) !=
            ScmParameterDecodeStatus::kOk) {
            return ScmParameterCollectStatus::kDecodeFailed;
        }

        if (parameter.role == ScmParameterRole::kInput) {
            if (ResolveScmParameterOperand(
                    &parameter.operand, read_access, &parameter.value) !=
                ScmParameterResolveStatus::kOk) {
                return ScmParameterCollectStatus::kInputResolveFailed;
            }
        } else if (parameter.role == ScmParameterRole::kOutput) {
            if (!IsWritableDestination(parameter.operand.type)) {
                return ScmParameterCollectStatus::kInvalidOutputDestination;
            }
        } else {
            return ScmParameterCollectStatus::kInvalidArgument;
        }

        collected.push_back(std::move(parameter));
    }

    *cursor = candidate;
    *output = std::move(collected);
    return ScmParameterCollectStatus::kOk;
}

}  // namespace scm_vm
}  // namespace cleomod
