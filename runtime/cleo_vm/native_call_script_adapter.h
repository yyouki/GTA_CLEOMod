#pragma once

#include "native_call_marshalling.h"

#include <cstdint>

namespace cleomod {
namespace scm_vm {

// The adapter maps these requests to the legacy game operations:
// i/f -> CollectParameters(1); ref/resi/resf -> GetPointerToScriptVariable.
enum class NativeCallReadKind : uint8_t {
    kI32,
    kF32,
    kPointer,
    kResultI32,
    kResultF32
};

// Return zero on success. The adapter writes a 32-bit payload for i/f and a
// full-width uintptr_t value for pointer/result-destination requests.
using NativeCallTokenReader = int32_t (*)(
    void* context, NativeCallReadKind kind, uint64_t* value);

enum class NativeCallAdapterStatus : uint8_t {
    kOk,
    kInvalidInput,
    kReadFailed,
    kMalformedTokenStream,
    kNullPointer,
    kMarshalFailed
};

// Replays the decoded token stream in its original order, then prepares the
// AAPCS64 call plan. Output is cleared on every failure.
NativeCallAdapterStatus ReadAndPrepareLegacyNativeCall(
    const NativeCallSignature& signature,
    NativeCallTokenReader reader,
    void* reader_context,
    NativeCallPlan* plan);

}  // namespace scm_vm
}  // namespace cleomod
