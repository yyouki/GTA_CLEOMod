#include "aapcs64_argument_marshalling.h"

#include <cstring>

namespace cleomod {
namespace arm64 {
namespace {

uint32_t FloatToBits(float value) {
    uint32_t bits = 0;
    static_assert(sizeof(bits) == sizeof(value),
                  "F32 argument must be exactly 32 bits.");
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

bool AppendStackSlot(Aapcs64CallFrame* frame, uint64_t value) {
    if (frame->stack_slot_count >= kAapcs64MaximumStackSlots) {
        return false;
    }
    frame->stack_slots[frame->stack_slot_count++] = value;
    return true;
}

}  // namespace

Aapcs64CallStatus BuildAapcs64CallFrame(
    const cleo_arm64_native_argument_v1* arguments,
    uint32_t argument_count,
    Aapcs64CallFrame* frame) {
    if (frame == nullptr || (argument_count != 0U && arguments == nullptr)) {
        return Aapcs64CallStatus::kInvalidArguments;
    }
    if (argument_count > kAapcs64MaximumArgumentCount) {
        return Aapcs64CallStatus::kTooManyArguments;
    }

    *frame = {};
    uint32_t next_gpr = 0;
    uint32_t next_fpr = 0;

    for (uint32_t index = 0; index < argument_count; ++index) {
        const cleo_arm64_native_argument_v1& argument = arguments[index];
        if (argument.reserved != 0U) {
            return Aapcs64CallStatus::kInvalidArguments;
        }

        switch (argument.kind) {
            case CLEO_ARM64_ARGUMENT_I32: {
                // The unused upper bits are unspecified by AAPCS64.
                const uint64_t value =
                    static_cast<uint32_t>(argument.value.i32);
                if (next_gpr < kAapcs64ArgumentRegisterCount) {
                    frame->gpr[next_gpr++] = value;
                } else if (!AppendStackSlot(frame, value)) {
                    return Aapcs64CallStatus::kTooManyArguments;
                }
                break;
            }
            case CLEO_ARM64_ARGUMENT_U32: {
                const uint64_t value = argument.value.u32;
                if (next_gpr < kAapcs64ArgumentRegisterCount) {
                    frame->gpr[next_gpr++] = value;
                } else if (!AppendStackSlot(frame, value)) {
                    return Aapcs64CallStatus::kTooManyArguments;
                }
                break;
            }
            case CLEO_ARM64_ARGUMENT_POINTER: {
                const uint64_t value =
                    static_cast<uint64_t>(argument.value.pointer);
                if (next_gpr < kAapcs64ArgumentRegisterCount) {
                    frame->gpr[next_gpr++] = value;
                } else if (!AppendStackSlot(frame, value)) {
                    return Aapcs64CallStatus::kTooManyArguments;
                }
                break;
            }
            case CLEO_ARM64_ARGUMENT_F32: {
                const uint32_t bits = FloatToBits(argument.value.f32);
                if (next_fpr < kAapcs64ArgumentRegisterCount) {
                    frame->fpr[next_fpr++] = bits;
                } else if (!AppendStackSlot(frame, bits)) {
                    return Aapcs64CallStatus::kTooManyArguments;
                }
                break;
            }
            default:
                return Aapcs64CallStatus::kInvalidArgumentKind;
        }
    }

    return Aapcs64CallStatus::kOk;
}

}  // namespace arm64
}  // namespace cleomod
