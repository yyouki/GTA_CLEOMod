#include "../runtime/cleo_vm/scm_control_flow_vm.h"

#include <cassert>
#include <cstdint>
#include <vector>

namespace {

using cleomod::scm_vm::StepControlFlow;
using cleomod::scm_vm::StepStatus;
using cleomod::scm_vm::VmConfig;
using cleomod::scm_vm::VmState;

void WriteU16(std::vector<uint8_t>* code, std::size_t offset, uint16_t value) {
    (*code)[offset] = static_cast<uint8_t>(value & 0xFFU);
    (*code)[offset + 1U] = static_cast<uint8_t>((value >> 8U) & 0xFFU);
}

void WriteU32(std::vector<uint8_t>* code, std::size_t offset, uint32_t value) {
    for (uint32_t byte = 0; byte < 4U; ++byte) {
        (*code)[offset + byte] =
            static_cast<uint8_t>((value >> (byte * 8U)) & 0xFFU);
    }
}

void WriteBranch(
    std::vector<uint8_t>* code,
    uint32_t ip,
    uint16_t opcode,
    uint8_t parameter_type,
    uint32_t encoded_label) {
    WriteU16(code, ip, opcode);
    (*code)[ip + 2U] = parameter_type;
    WriteU32(code, ip + 3U, encoded_label);
}

void TestUnconditionalJump() {
    std::vector<uint8_t> code(16U, 0U);
    WriteBranch(&code, 0U, cleomod::scm_vm::kOpcodeJump, 1U, 10U);

    VmState state;
    const auto result = StepControlFlow(code.data(), code.size(), &state);

    assert(result.status == StepStatus::kHandled);
    assert(result.opcode == cleomod::scm_vm::kOpcodeJump);
    assert(state.instruction_pointer == 10U);
    assert(state.return_stack.empty());
}

void TestConditionalBranches() {
    std::vector<uint8_t> code(20U, 0U);
    WriteBranch(&code, 0U, cleomod::scm_vm::kOpcodeJumpIfTrue, 1U, 12U);
    WriteBranch(&code, 7U, cleomod::scm_vm::kOpcodeJumpIfFalse, 1U, 15U);

    VmState state;
    state.compare_flag = false;
    auto result = StepControlFlow(code.data(), code.size(), &state);
    assert(result.status == StepStatus::kHandled);
    assert(state.instruction_pointer == 7U);  // JF is processed next.
    
    state.compare_flag = false;
    result = StepControlFlow(code.data(), code.size(), &state);
    assert(result.status == StepStatus::kHandled);
    assert(state.instruction_pointer == 15U);

    state.instruction_pointer = 0U;
    state.compare_flag = true;
    result = StepControlFlow(code.data(), code.size(), &state);
    assert(result.status == StepStatus::kHandled);
    assert(state.instruction_pointer == 12U);
}

void TestCallAndReturn() {
    std::vector<uint8_t> code(20U, 0U);
    WriteBranch(&code, 0U, cleomod::scm_vm::kOpcodeCall, 1U, 9U);
    WriteU16(&code, 9U, cleomod::scm_vm::kOpcodeReturn);

    VmState state;
    auto result = StepControlFlow(code.data(), code.size(), &state);
    assert(result.status == StepStatus::kHandled);
    assert(state.instruction_pointer == 9U);
    assert(state.return_stack.size() == 1U);
    assert(state.return_stack.back() == 7U);

    result = StepControlFlow(code.data(), code.size(), &state);
    assert(result.status == StepStatus::kHandled);
    assert(state.instruction_pointer == 7U);
    assert(state.return_stack.empty());
}

void TestCallStackLimitAndUnderflow() {
    std::vector<uint8_t> code(24U, 0U);
    WriteBranch(&code, 0U, cleomod::scm_vm::kOpcodeCall, 1U, 9U);
    WriteBranch(&code, 9U, cleomod::scm_vm::kOpcodeCall, 1U, 18U);

    VmState state;
    VmConfig config;
    config.maximum_call_depth = 1U;

    auto result = StepControlFlow(code.data(), code.size(), &state, config);
    assert(result.status == StepStatus::kHandled);
    result = StepControlFlow(code.data(), code.size(), &state, config);
    assert(result.status == StepStatus::kCallStackOverflow);
    assert(state.instruction_pointer == 9U);
    assert(state.return_stack.size() == 1U);

    state.instruction_pointer = 0U;
    state.return_stack.clear();
    WriteU16(&code, 0U, cleomod::scm_vm::kOpcodeReturn);
    result = StepControlFlow(code.data(), code.size(), &state, config);
    assert(result.status == StepStatus::kCallStackUnderflow);
    assert(state.instruction_pointer == 0U);
}

void TestLegacyNegativeLabelEncoding() {
    std::vector<uint8_t> code(16U, 0U);
    WriteBranch(&code, 0U, cleomod::scm_vm::kOpcodeJump, 1U,
                static_cast<uint32_t>(-10));

    VmState state;
    const auto result = StepControlFlow(code.data(), code.size(), &state);
    assert(result.status == StepStatus::kHandled);
    assert(state.instruction_pointer == 10U);
}

void TestExtendedLabelParameterType() {
    std::vector<uint8_t> code(16U, 0U);
    WriteBranch(&code, 0U, cleomod::scm_vm::kOpcodeJump, 6U, 10U);

    VmState state;
    auto result = StepControlFlow(code.data(), code.size(), &state);
    assert(result.status == StepStatus::kInvalidLabelType);
    assert(state.instruction_pointer == 0U);

    VmConfig config;
    config.allow_extended_label_type = true;
    result = StepControlFlow(code.data(), code.size(), &state, config);
    assert(result.status == StepStatus::kHandled);
    assert(state.instruction_pointer == 10U);
}

void TestRejectsMalformedAndOutOfRangeInstructions() {
    std::vector<uint8_t> code(8U, 0U);
    WriteBranch(&code, 0U, cleomod::scm_vm::kOpcodeJump, 2U, 4U);

    VmState state;
    auto result = StepControlFlow(code.data(), code.size(), &state);
    assert(result.status == StepStatus::kInvalidLabelType);
    assert(state.instruction_pointer == 0U);

    WriteBranch(&code, 0U, cleomod::scm_vm::kOpcodeJump, 1U, 40U);
    result = StepControlFlow(code.data(), code.size(), &state);
    assert(result.status == StepStatus::kInvalidLabelOffset);
    assert(state.instruction_pointer == 0U);

    result = StepControlFlow(code.data(), 6U, &state);
    assert(result.status == StepStatus::kTruncatedInstruction);
    assert(state.instruction_pointer == 0U);

    state.instruction_pointer = 8U;
    result = StepControlFlow(code.data(), code.size(), &state);
    assert(result.status == StepStatus::kInvalidInstructionPointer);

    result = StepControlFlow(nullptr, 0U, &state);
    assert(result.status == StepStatus::kInvalidState);

    result = StepControlFlow(code.data(), code.size(), nullptr);
    assert(result.status == StepStatus::kInvalidState);
}

void TestEndThreadAndDelegate() {
    std::vector<uint8_t> code(8U, 0U);
    VmState state;

    WriteU16(&code, 0U, cleomod::scm_vm::kOpcodeEndThread);
    auto result = StepControlFlow(code.data(), code.size(), &state);
    assert(result.status == StepStatus::kEndThread);
    assert(state.instruction_pointer == 0U);

    WriteU16(&code, 0U, cleomod::scm_vm::kOpcodeEndCustomThread);
    result = StepControlFlow(code.data(), code.size(), &state);
    assert(result.status == StepStatus::kEndThread);

    WriteU16(&code, 0U, 0x1234U);
    result = StepControlFlow(code.data(), code.size(), &state);
    assert(result.status == StepStatus::kDelegateToGame);
    assert(state.instruction_pointer == 0U);
}

void TestUnalignedBytecodeBase() {
    std::vector<uint8_t> storage(20U, 0U);
    uint8_t* code = storage.data() + 1U;
    std::vector<uint8_t> encoded(16U, 0U);
    WriteBranch(&encoded, 0U, cleomod::scm_vm::kOpcodeJump, 1U, 12U);
    for (std::size_t i = 0; i < encoded.size(); ++i) code[i] = encoded[i];

    VmState state;
    const auto result = StepControlFlow(code, 16U, &state);
    assert(result.status == StepStatus::kHandled);
    assert(state.instruction_pointer == 12U);
}

}  // namespace

int main() {
    TestUnconditionalJump();
    TestConditionalBranches();
    TestCallAndReturn();
    TestCallStackLimitAndUnderflow();
    TestLegacyNegativeLabelEncoding();
    TestExtendedLabelParameterType();
    TestRejectsMalformedAndOutOfRangeInstructions();
    TestEndThreadAndDelegate();
    TestUnalignedBytecodeBase();
}
