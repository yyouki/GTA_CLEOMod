#include "scm_control_flow_vm.h"

#include <cstring>
#include <limits>

namespace cleomod {
namespace scm_vm {
namespace {

uint16_t ReadU16(const uint8_t* bytes) {
    return static_cast<uint16_t>(bytes[0]) |
           static_cast<uint16_t>(static_cast<uint16_t>(bytes[1]) << 8U);
}

uint32_t ReadU32(const uint8_t* bytes) {
    return static_cast<uint32_t>(bytes[0]) |
           (static_cast<uint32_t>(bytes[1]) << 8U) |
           (static_cast<uint32_t>(bytes[2]) << 16U) |
           (static_cast<uint32_t>(bytes[3]) << 24U);
}

StepResult Result(
    StepStatus status,
    uint16_t opcode,
    uint32_t before,
    uint32_t after) {
    StepResult result;
    result.status = status;
    result.opcode = opcode;
    result.instruction_pointer_before = before;
    result.instruction_pointer_after = after;
    return result;
}

// The upstream CLEO 2.0.1 source computes code_base + signed_value for
// non-negative values and code_base - signed_value for negative values.
// That legacy encoding therefore resolves to the magnitude from code_base.
bool DecodeLegacyLabelOffset(uint32_t raw_value, uint32_t* label_offset) {
    if (label_offset == nullptr) {
        return false;
    }

    int32_t signed_value = 0;
    static_assert(sizeof(signed_value) == sizeof(raw_value),
                  "SCM label operands must be 32 bits.");
    std::memcpy(&signed_value, &raw_value, sizeof(signed_value));

    const int64_t magnitude =
        signed_value < 0
            ? -static_cast<int64_t>(signed_value)
            : static_cast<int64_t>(signed_value);
    if (magnitude > static_cast<int64_t>(
                         std::numeric_limits<uint32_t>::max())) {
        return false;
    }

    *label_offset = static_cast<uint32_t>(magnitude);
    return true;
}

}  // namespace

StepResult StepControlFlow(
    const uint8_t* code,
    std::size_t code_size,
    VmState* state,
    const VmConfig& config) {
    if (code == nullptr || state == nullptr ||
        code_size > static_cast<std::size_t>(
                        std::numeric_limits<uint32_t>::max())) {
        return Result(StepStatus::kInvalidState, 0, 0, 0);
    }

    const uint32_t before = state->instruction_pointer;
    if (static_cast<std::size_t>(before) >= code_size) {
        return Result(StepStatus::kInvalidInstructionPointer, 0, before,
                      before);
    }
    if (code_size - static_cast<std::size_t>(before) < 2U) {
        return Result(StepStatus::kTruncatedInstruction, 0, before, before);
    }

    const uint16_t opcode = ReadU16(code + before);
    const bool is_jump =
        opcode == kOpcodeJump ||
        opcode == kOpcodeJumpIfTrue ||
        opcode == kOpcodeJumpIfFalse ||
        opcode == kOpcodeCall;

    if (is_jump) {
        constexpr std::size_t kEncodedInstructionSize = 7U;
        if (code_size - static_cast<std::size_t>(before) <
            kEncodedInstructionSize) {
            return Result(StepStatus::kTruncatedInstruction, opcode, before,
                          before);
        }

        const uint8_t parameter_type = code[before + 2U];
        if (parameter_type != 1U &&
            !(config.allow_extended_label_type && parameter_type == 6U)) {
            return Result(StepStatus::kInvalidLabelType, opcode, before,
                          before);
        }

        const uint32_t raw_offset = ReadU32(code + before + 3U);
        uint32_t target_offset = 0;
        if (!DecodeLegacyLabelOffset(raw_offset, &target_offset) ||
            static_cast<std::size_t>(target_offset) >= code_size) {
            return Result(StepStatus::kInvalidLabelOffset, opcode, before,
                          before);
        }

        const uint32_t next_instruction = before + kEncodedInstructionSize;
        const bool take_branch =
            opcode == kOpcodeJump ||
            opcode == kOpcodeCall ||
            (opcode == kOpcodeJumpIfTrue && state->compare_flag) ||
            (opcode == kOpcodeJumpIfFalse && !state->compare_flag);

        if (!take_branch) {
            state->instruction_pointer = next_instruction;
            return Result(StepStatus::kHandled, opcode, before,
                          state->instruction_pointer);
        }

        if (opcode == kOpcodeCall) {
            if (state->return_stack.size() >= config.maximum_call_depth) {
                return Result(StepStatus::kCallStackOverflow, opcode, before,
                              before);
            }
            state->return_stack.push_back(next_instruction);
        }

        state->instruction_pointer = target_offset;
        return Result(StepStatus::kHandled, opcode, before,
                      state->instruction_pointer);
    }

    if (opcode == kOpcodeReturn) {
        if (state->return_stack.empty()) {
            return Result(StepStatus::kCallStackUnderflow, opcode, before,
                          before);
        }

        state->instruction_pointer = state->return_stack.back();
        state->return_stack.pop_back();
        return Result(StepStatus::kHandled, opcode, before,
                      state->instruction_pointer);
    }

    if (opcode == kOpcodeEndThread ||
        opcode == kOpcodeEndCustomThread) {
        return Result(StepStatus::kEndThread, opcode, before, before);
    }

    // The game VM owns normal SCM opcodes and any opcode not handled here.
    return Result(StepStatus::kDelegateToGame, opcode, before, before);
}

}  // namespace scm_vm
}  // namespace cleomod
