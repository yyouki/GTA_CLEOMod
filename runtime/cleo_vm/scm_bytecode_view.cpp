#include "scm_bytecode_view.h"

#include <limits>

namespace cleomod {
namespace scm_vm {

ScmBytecodeViewStatus ResolveScmBytecodeView(
    const uint8_t* script_base,
    const uint8_t* current_instruction_pointer,
    const ScmBytecodeRegion* regions,
    size_t region_count,
    ScmBytecodeView* view) {
    if (view == nullptr ||
        script_base == nullptr ||
        current_instruction_pointer == nullptr ||
        (region_count != 0U && regions == nullptr)) {
        return ScmBytecodeViewStatus::kInvalidInput;
    }

    *view = {};
    const uintptr_t base =
        reinterpret_cast<uintptr_t>(script_base);
    const uintptr_t cursor =
        reinterpret_cast<uintptr_t>(current_instruction_pointer);

    bool matched = false;
    uintptr_t matched_end = 0U;

    for (size_t index = 0U; index < region_count; ++index) {
        const ScmBytecodeRegion& region = regions[index];
        if (region.begin == nullptr || region.size == 0U) {
            continue;
        }

        const uintptr_t region_begin =
            reinterpret_cast<uintptr_t>(region.begin);
        if (region.size >
            std::numeric_limits<uintptr_t>::max() - region_begin) {
            return ScmBytecodeViewStatus::kInvalidRegion;
        }
        const uintptr_t region_end =
            region_begin + static_cast<uintptr_t>(region.size);

        if (base < region_begin || base >= region_end) {
            continue;
        }
        if (cursor < base || cursor > region_end) {
            return ScmBytecodeViewStatus::kInstructionPointerOutOfRange;
        }
        if (matched) {
            return ScmBytecodeViewStatus::kAmbiguousRegion;
        }

        matched = true;
        matched_end = region_end;
    }

    if (!matched) {
        return ScmBytecodeViewStatus::kNoMatchingRegion;
    }

    const uintptr_t remaining = matched_end - base;
    const uintptr_t offset = cursor - base;
    if (remaining > std::numeric_limits<uint32_t>::max() ||
        offset > std::numeric_limits<uint32_t>::max()) {
        return ScmBytecodeViewStatus::kTooLarge;
    }

    view->begin = script_base;
    view->size = static_cast<size_t>(remaining);
    view->instruction_pointer = static_cast<uint32_t>(offset);
    return ScmBytecodeViewStatus::kOk;
}

ScmOpcodeReadStatus ReadScmOpcodeAtCurrentIP(
    const ScmBytecodeView& view,
    uint16_t* opcode) {
    if (opcode == nullptr || view.begin == nullptr) {
        return ScmOpcodeReadStatus::kInvalidInput;
    }
    if (view.instruction_pointer > view.size ||
        view.size - view.instruction_pointer < 2U) {
        return ScmOpcodeReadStatus::kTruncated;
    }

    const size_t offset = view.instruction_pointer;
    *opcode = static_cast<uint16_t>(view.begin[offset]) |
              static_cast<uint16_t>(
                  static_cast<uint16_t>(view.begin[offset + 1U]) << 8U);
    return ScmOpcodeReadStatus::kOk;
}

}  // namespace scm_vm
}  // namespace cleomod
