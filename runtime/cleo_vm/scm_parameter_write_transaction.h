#pragma once

#include "scm_parameter_sequence.h"

#include <cstddef>
#include <cstdint>

namespace cleomod {
namespace scm_vm {

// stage() must only stage data in adapter-owned temporary storage. commit()
// must publish every staged write atomically; on false, it must publish none.
// rollback() discards staged state and is safe after a failed begin, stage, or commit.
struct ScmParameterWriteTransactionAccess {
    void* context = nullptr;
    bool (*begin)(void* context) = nullptr;
    bool (*stage)(
        void* context,
        const ScmParameterOperand* destination,
        const ScmParameterValue* value) = nullptr;
    bool (*commit)(void* context) = nullptr;
    void (*rollback)(void* context) = nullptr;
};

enum class ScmParameterBatchWriteStatus : uint8_t {
    kOk,
    kInvalidArgument,
    kOutputCountMismatch,
    kInvalidDestination,
    kValueKindMismatch,
    kInvalidStringWidth,
    kInvalidArrayDescriptor,
    kMissingCallback,
    kBeginFailed,
    kStageFailed,
    kCommitFailed
};

// Writes output-role parameters in bytecode order. The adapter transaction
// prevents partial visible writes if any stage fails.
ScmParameterBatchWriteStatus WriteScmParameterOutputsTransactional(
    const ScmCollectedParameter* parameters,
    std::size_t parameter_count,
    const ScmParameterValue* output_values,
    std::size_t output_value_count,
    const ScmParameterWriteTransactionAccess* access);

}  // namespace scm_vm
}  // namespace cleomod
