#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cleomod {
namespace scm_vm {

// These values are the legacy CLEO Android control-flow opcode numbers.
constexpr uint16_t kOpcodeJump = 0x0002;
constexpr uint16_t kOpcodeJumpIfTrue = 0x004C;
constexpr uint16_t kOpcodeJumpIfFalse = 0x004D;
constexpr uint16_t kOpcodeReturn = 0x0051;
constexpr uint16_t kOpcodeCall = 0x0050;
constexpr uint16_t kOpcodeEndThread = 0x004E;
constexpr uint16_t kOpcodeEndCustomThread = 0x05DC;

enum class StepStatus : uint8_t {
    kHandled,
    kDelegateToGame,
    kEndThread,
    kInvalidState,
    kInvalidInstructionPointer,
    kTruncatedInstruction,
    kInvalidLabelType,
    kInvalidLabelOffset,
    kCallStackOverflow,
    kCallStackUnderflow
};

struct VmState {
    uint32_t instruction_pointer = 0;
    bool compare_flag = false;
    std::vector<uint32_t> return_stack;
};

struct VmConfig {
    // CLEO Android's LCS/VCS formats also use parameter type 6 for labels.
    bool allow_extended_label_type = false;

    // This is a host-side safety limit, not a claim about every GTA thread layout.
    uint32_t maximum_call_depth = 32;
};

struct StepResult {
    StepStatus status = StepStatus::kInvalidState;
    uint16_t opcode = 0;
    uint32_t instruction_pointer_before = 0;
    uint32_t instruction_pointer_after = 0;
};

// Processes only CLEO's custom control-flow opcodes. Unknown opcodes remain
// untouched so a game-specific adapter can pass them to the game's VM.
StepResult StepControlFlow(
    const uint8_t* code,
    std::size_t code_size,
    VmState* state,
    const VmConfig& config = VmConfig{});

}  // namespace scm_vm
}  // namespace cleomod
