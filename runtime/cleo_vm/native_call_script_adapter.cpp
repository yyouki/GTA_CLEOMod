#include "native_call_script_adapter.h"

#include <limits>
#include <utility>
#include <vector>

namespace cleomod {
namespace scm_vm {
namespace {

bool IsArgumentToken(NativeCallTokenKind token) {
    return token == NativeCallTokenKind::kI32 ||
           token == NativeCallTokenKind::kF32 ||
           token == NativeCallTokenKind::kPointer;
}

NativeCallReadKind ToReadKind(NativeCallTokenKind token) {
    switch (token) {
        case NativeCallTokenKind::kI32: return NativeCallReadKind::kI32;
        case NativeCallTokenKind::kF32: return NativeCallReadKind::kF32;
        case NativeCallTokenKind::kPointer: return NativeCallReadKind::kPointer;
        case NativeCallTokenKind::kResultI32: return NativeCallReadKind::kResultI32;
        case NativeCallTokenKind::kResultF32: return NativeCallReadKind::kResultF32;
    }
    return static_cast<NativeCallReadKind>(0xFFU);
}

}  // namespace

NativeCallAdapterStatus ReadAndPrepareLegacyNativeCall(
    const NativeCallSignature& signature,
    NativeCallTokenReader reader,
    void* reader_context,
    NativeCallPlan* plan) {
    if (plan == nullptr) return NativeCallAdapterStatus::kInvalidInput;
    *plan = {};
    if (reader == nullptr) return NativeCallAdapterStatus::kInvalidInput;
    if (signature.tokens.empty() ||
        signature.arguments.size() > std::numeric_limits<uint32_t>::max()) {
        return NativeCallAdapterStatus::kMalformedTokenStream;
    }

    std::vector<uint64_t> raw_values;
    raw_values.reserve(signature.arguments.size());
    uintptr_t result_destination = 0U;
    std::size_t argument_index = 0U;
    bool saw_result_sink = false;

    for (const NativeCallTokenKind token : signature.tokens) {
        if (IsArgumentToken(token)) {
            if (argument_index >= signature.arguments.size()) {
                return NativeCallAdapterStatus::kMalformedTokenStream;
            }
            const NativeArgumentKind expected =
                token == NativeCallTokenKind::kI32 ? NativeArgumentKind::kI32 :
                token == NativeCallTokenKind::kF32 ? NativeArgumentKind::kF32 :
                                                     NativeArgumentKind::kPointer;
            if (signature.arguments[argument_index] != expected) {
                return NativeCallAdapterStatus::kMalformedTokenStream;
            }
        } else if (token == NativeCallTokenKind::kResultI32 ||
                   token == NativeCallTokenKind::kResultF32) {
            const NativeResultSinkKind expected =
                token == NativeCallTokenKind::kResultI32
                    ? NativeResultSinkKind::kI32 : NativeResultSinkKind::kF32;
            if (saw_result_sink || signature.result_sink != expected) {
                return NativeCallAdapterStatus::kMalformedTokenStream;
            }
            saw_result_sink = true;
        } else {
            return NativeCallAdapterStatus::kMalformedTokenStream;
        }

        uint64_t value = 0U;
        if (reader(reader_context, ToReadKind(token), &value) != 0) {
            return NativeCallAdapterStatus::kReadFailed;
        }

        if (IsArgumentToken(token)) {
            if (token == NativeCallTokenKind::kPointer && value == 0U) {
                return NativeCallAdapterStatus::kNullPointer;
            }
            raw_values.push_back(value);
            ++argument_index;
        } else {
            if (value == 0U || value > std::numeric_limits<uintptr_t>::max()) {
                return NativeCallAdapterStatus::kNullPointer;
            }
            result_destination = static_cast<uintptr_t>(value);
        }
    }

    if (argument_index != signature.arguments.size() ||
        saw_result_sink !=
            (signature.result_sink != NativeResultSinkKind::kNone)) {
        return NativeCallAdapterStatus::kMalformedTokenStream;
    }

    NativeCallPlan prepared;
    const NativeCallMarshalStatus status = PrepareLegacyNativeCall(
        signature, raw_values.data(), raw_values.size(), result_destination,
        &prepared);
    if (status != NativeCallMarshalStatus::kOk) {
        return NativeCallAdapterStatus::kMarshalFailed;
    }
    *plan = std::move(prepared);
    return NativeCallAdapterStatus::kOk;
}

}  // namespace scm_vm
}  // namespace cleomod
