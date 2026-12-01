#pragma once

#include "native_call_signature.h"
#include "../arm64/cleo_arm64_runtime_api.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cleomod {
namespace scm_vm {

enum class NativeCallMarshalStatus : uint8_t {
    kOk,
    kInvalidInput,
    kArgumentCountMismatch,
    kTooManyArguments,
    kInvalidArgumentKind,
    kNullReference,
    kMissingResultDestination,
    kUnexpectedResultDestination
};

/*
 * A prepared call contains ABI-typed arguments and result metadata only.
 * The game adapter supplies raw SCM words and real native variable pointers;
 * this module never reads CRunningScript or dereferences those pointers.
 * result_destination is borrowed and must be consumed before the adapter's
 * script-variable pointer lifetime expires.
 */
struct NativeCallPlan {
    std::vector<cleo_arm64_native_argument_v1> arguments;
    cleo_arm64_native_result_v1 result = {};
    uintptr_t result_destination = 0;
    bool has_result_destination = false;
};

// raw_values stores one 64-bit slot per signature argument: i/f use the low
// 32-bit payload, while ref uses the full native pointer value.
NativeCallMarshalStatus PrepareLegacyNativeCall(
    const NativeCallSignature& signature,
    const uint64_t* raw_values,
    std::size_t raw_value_count,
    uintptr_t result_destination,
    NativeCallPlan* plan);

}  // namespace scm_vm
}  // namespace cleomod
