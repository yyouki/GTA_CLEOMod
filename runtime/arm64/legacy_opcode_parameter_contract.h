#pragma once

#include <cstdint>

namespace cleomod {
namespace arm64 {
namespace gtasa210 {

// Reads the label-offset operand before advancing to the result variable.
template <
    typename ReadUnsignedParameter,
    typename GetVariableDestination,
    typename Destination>
bool ReadGetLabelPointerOperands(
    ReadUnsignedParameter&& read_unsigned_parameter,
    GetVariableDestination&& get_variable_destination,
    uint32_t* label_offset,
    Destination** destination) {
    if (label_offset == nullptr || destination == nullptr) {
        return false;
    }

    *label_offset = 0U;
    *destination = nullptr;

    // Preserve the original 0AC6 bytecode order: offset, then destination.
    if (!read_unsigned_parameter(label_offset)) {
        return false;
    }

    *destination = get_variable_destination();
    return *destination != nullptr;
}

}  // namespace gtasa210
}  // namespace arm64
}  // namespace cleomod
