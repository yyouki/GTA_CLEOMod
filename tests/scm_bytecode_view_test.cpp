#include "../runtime/cleo_vm/scm_bytecode_view.h"

#include <cassert>
#include <cstdint>

namespace {

void TestResolvesScriptBaseInsideKnownRegion() {
    uint8_t bytes[64] = {};
    bytes[26] = 0xDE;
    bytes[27] = 0x0D;
    const cleomod::scm_vm::ScmBytecodeRegion regions[] = {
        {bytes, sizeof(bytes)}
    };
    cleomod::scm_vm::ScmBytecodeView view;
    assert(cleomod::scm_vm::ResolveScmBytecodeView(
        bytes + 10, bytes + 26, regions, 1U, &view) ==
        cleomod::scm_vm::ScmBytecodeViewStatus::kOk);
    assert(view.begin == bytes + 10);
    assert(view.size == 54U);
    assert(view.instruction_pointer == 16U);
    uint16_t opcode = 0U;
    assert(cleomod::scm_vm::ReadScmOpcodeAtCurrentIP(view, &opcode) ==
           cleomod::scm_vm::ScmOpcodeReadStatus::kOk);
    assert(opcode == 0x0DDEU);
}

void TestRejectsUnknownAndAmbiguousRegions() {
    uint8_t first[32] = {};
    uint8_t second[32] = {};
    const cleomod::scm_vm::ScmBytecodeRegion region[] = {
        {first, sizeof(first)}
    };
    cleomod::scm_vm::ScmBytecodeView view;
    assert(cleomod::scm_vm::ResolveScmBytecodeView(
        second, second, region, 1U, &view) ==
        cleomod::scm_vm::ScmBytecodeViewStatus::kNoMatchingRegion);

    const cleomod::scm_vm::ScmBytecodeRegion overlapping[] = {
        {first, sizeof(first)},
        {first + 4, sizeof(first) - 4U}
    };
    assert(cleomod::scm_vm::ResolveScmBytecodeView(
        first + 8, first + 10, overlapping, 2U, &view) ==
        cleomod::scm_vm::ScmBytecodeViewStatus::kAmbiguousRegion);
}

void TestRejectsInstructionPointerOutsideRegion() {
    // Keep the test pointer inside the actual array object while outside the
    // smaller registered region, avoiding an out-of-object C++ pointer.
    uint8_t bytes[32] = {};
    const cleomod::scm_vm::ScmBytecodeRegion regions[] = {
        {bytes, 16U}
    };
    cleomod::scm_vm::ScmBytecodeView view;
    assert(cleomod::scm_vm::ResolveScmBytecodeView(
        bytes + 4, bytes + 3, regions, 1U, &view) ==
        cleomod::scm_vm::ScmBytecodeViewStatus::kInstructionPointerOutOfRange);
    assert(cleomod::scm_vm::ResolveScmBytecodeView(
        bytes + 4, bytes + 17, regions, 1U, &view) ==
        cleomod::scm_vm::ScmBytecodeViewStatus::kInstructionPointerOutOfRange);
}

void TestAllowsEndCursorButRejectsTruncatedOpcode() {
    uint8_t bytes[4] = {0x34, 0x12, 0x00, 0x00};
    const cleomod::scm_vm::ScmBytecodeRegion regions[] = {
        {bytes, sizeof(bytes)}
    };
    cleomod::scm_vm::ScmBytecodeView view;
    assert(cleomod::scm_vm::ResolveScmBytecodeView(
        bytes, bytes + sizeof(bytes), regions, 1U, &view) ==
        cleomod::scm_vm::ScmBytecodeViewStatus::kOk);
    uint16_t opcode = 0U;
    assert(cleomod::scm_vm::ReadScmOpcodeAtCurrentIP(view, &opcode) ==
           cleomod::scm_vm::ScmOpcodeReadStatus::kTruncated);
    view.instruction_pointer = 0U;
    assert(cleomod::scm_vm::ReadScmOpcodeAtCurrentIP(view, &opcode) ==
           cleomod::scm_vm::ScmOpcodeReadStatus::kOk);
    assert(opcode == 0x1234U);
}

void TestRejectsInvalidArguments() {
    uint8_t bytes[8] = {};
    cleomod::scm_vm::ScmBytecodeView view;
    assert(cleomod::scm_vm::ResolveScmBytecodeView(
        nullptr, bytes, nullptr, 0U, &view) ==
        cleomod::scm_vm::ScmBytecodeViewStatus::kInvalidInput);
    assert(cleomod::scm_vm::ResolveScmBytecodeView(
        bytes, bytes, nullptr, 1U, &view) ==
        cleomod::scm_vm::ScmBytecodeViewStatus::kInvalidInput);
    assert(cleomod::scm_vm::ReadScmOpcodeAtCurrentIP(
        view, nullptr) == cleomod::scm_vm::ScmOpcodeReadStatus::kInvalidInput);
}

}  // namespace

int main() {
    TestResolvesScriptBaseInsideKnownRegion();
    TestRejectsUnknownAndAmbiguousRegions();
    TestRejectsInstructionPointerOutsideRegion();
    TestAllowsEndCursorButRejectsTruncatedOpcode();
    TestRejectsInvalidArguments();
}
