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

    uint32_t parsed_offset = 0U;
    // Preserve the original 0AC6 bytecode order: offset, then destination.
    if (!read_unsigned_parameter(&parsed_offset)) {
        return false;
    }

    Destination* parsed_destination = get_variable_destination();
    if (parsed_destination == nullptr) {
        return false;
    }

    // Publish both outputs only after both operand operations succeed.
    *label_offset = parsed_offset;
    *destination = parsed_destination;
    return true;
}

}  // namespace gtasa210
}  // namespace arm64
}  // namespace cleomod
