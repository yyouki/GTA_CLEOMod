#pragma once

#include "scm_parameter_reader.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cleomod {
namespace scm_vm {

enum class ScmParameterRole : uint8_t {
    kInput,
    kOutput
};

struct ScmCollectedParameter {
    ScmParameterRole role = ScmParameterRole::kInput;
    ScmParameterOperand operand;
    ScmParameterValue value;
};

enum class ScmParameterCollectStatus : uint8_t {
    kOk,
    kInvalidArgument,
    kDecodeFailed,
    kInputResolveFailed,
    kInvalidOutputDestination
};

// Collect exactly role_count operands in bytecode order. Inputs are resolved;
// outputs remain decoded destinations for a later writer. Cursor and output
// are committed together only after every operand succeeds.
ScmParameterCollectStatus CollectScmParameterSequence(
    BytecodeCursor* cursor,
    const ScmParameterRole* roles,
    std::size_t role_count,
    const ScmParameterReadAccess* read_access,
    std::vector<ScmCollectedParameter>* output);

}  // namespace scm_vm
}  // namespace cleomod
