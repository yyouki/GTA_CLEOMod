#include "native_call_marshalling.h"

#include "../arm64/aapcs64_argument_marshalling.h"

#include <cstring>
#include <utility>

namespace cleomod {
namespace scm_vm {
namespace {

int32_t DecodeI32(uint32_t bits) {
    int32_t value = 0;
    static_assert(sizeof(value) == sizeof(bits),
                  "SCM integer arguments must be 32 bits.");
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

float DecodeF32(uint32_t bits) {
    float value = 0.0F;
    static_assert(sizeof(value) == sizeof(bits),
                  "SCM float arguments must be 32 bits.");
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

}  // namespace

NativeCallMarshalStatus PrepareLegacyNativeCall(
    const NativeCallSignature& signature,
    const uint64_t* raw_values,
    std::size_t raw_value_count,
    uintptr_t result_destination,
    NativeCallPlan* plan) {
    if (plan == nullptr) {
        return NativeCallMarshalStatus::kInvalidInput;
    }
    *plan = {};
    if (raw_value_count != 0U && raw_values == nullptr) {
        return NativeCallMarshalStatus::kInvalidInput;
    }

    if (signature.arguments.size() != raw_value_count) {
        return NativeCallMarshalStatus::kArgumentCountMismatch;
    }
    if (raw_value_count > arm64::kAapcs64MaximumArgumentCount) {
        return NativeCallMarshalStatus::kTooManyArguments;
    }
    if (signature.result_sink == NativeResultSinkKind::kNone) {
        if (result_destination != 0U) {
            return NativeCallMarshalStatus::kUnexpectedResultDestination;
        }
    } else if (result_destination == 0U) {
        return NativeCallMarshalStatus::kMissingResultDestination;
    }

    NativeCallPlan prepared;
    prepared.arguments.reserve(raw_value_count);

    for (std::size_t index = 0; index < raw_value_count; ++index) {
        cleo_arm64_native_argument_v1 argument = {};
        const uint32_t low_bits = static_cast<uint32_t>(raw_values[index]);

        switch (signature.arguments[index]) {
            case NativeArgumentKind::kI32:
                argument.kind = CLEO_ARM64_ARGUMENT_I32;
                argument.value.i32 = DecodeI32(low_bits);
                break;
            case NativeArgumentKind::kF32:
                argument.kind = CLEO_ARM64_ARGUMENT_F32;
                argument.value.f32 = DecodeF32(low_bits);
                break;
            case NativeArgumentKind::kPointer:
                if (raw_values[index] == 0U) {
                    return NativeCallMarshalStatus::kNullReference;
                }
                argument.kind = CLEO_ARM64_ARGUMENT_POINTER;
                argument.value.pointer =
                    static_cast<uintptr_t>(raw_values[index]);
                break;
            default:
                return NativeCallMarshalStatus::kInvalidArgumentKind;
        }

        prepared.arguments.push_back(argument);
    }

    switch (signature.result_sink) {
        case NativeResultSinkKind::kNone:
            break;
        case NativeResultSinkKind::kI32:
            prepared.result.kind = CLEO_ARM64_ARGUMENT_I32;
            prepared.result_destination = result_destination;
            prepared.has_result_destination = true;
            break;
        case NativeResultSinkKind::kF32:
            prepared.result.kind = CLEO_ARM64_ARGUMENT_F32;
            prepared.result_destination = result_destination;
            prepared.has_result_destination = true;
            break;
        default:
            return NativeCallMarshalStatus::kInvalidArgumentKind;
    }

    *plan = std::move(prepared);
    return NativeCallMarshalStatus::kOk;
}

}  // namespace scm_vm
}  // namespace cleomod
