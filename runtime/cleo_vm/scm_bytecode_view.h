#pragma once

#include <cstddef>
#include <cstdint>

namespace cleomod {
namespace scm_vm {

struct ScmBytecodeRegion {
    const uint8_t* begin = nullptr;
    size_t size = 0U;
};

struct ScmBytecodeView {
    const uint8_t* begin = nullptr;
    size_t size = 0U;
    uint32_t instruction_pointer = 0U;
};

enum class ScmBytecodeViewStatus : uint8_t {
    kOk,
    kInvalidInput,
    kInvalidRegion,
    kNoMatchingRegion,
    kAmbiguousRegion,
    kInstructionPointerOutOfRange,
    kTooLarge
};

enum class ScmOpcodeReadStatus : uint8_t {
    kOk,
    kInvalidInput,
    kTruncated
};

ScmBytecodeViewStatus ResolveScmBytecodeView(
    const uint8_t* script_base,
    const uint8_t* current_instruction_pointer,
    const ScmBytecodeRegion* regions,
    size_t region_count,
    ScmBytecodeView* view);

ScmOpcodeReadStatus ReadScmOpcodeAtCurrentIP(
    const ScmBytecodeView& view,
    uint16_t* opcode);

}  // namespace scm_vm
}  // namespace cleomod
