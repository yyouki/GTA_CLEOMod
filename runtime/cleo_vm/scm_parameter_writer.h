#pragma once

#include "scm_parameter_reader.h"

#include <cstddef>
#include <cstdint>

namespace cleomod {
namespace scm_vm {

// Adapter writes must validate the target range before changing game memory.
// For string writes, exactly width bytes are copied.
struct ScmParameterWriteAccess {
    void* context = nullptr;
    bool (*read_number_variable)(
        void* context, bool is_global, uint16_t variable_index,
        uint32_t* raw_bits) = nullptr;
    bool (*write_number_variable)(
        void* context, bool is_global, uint16_t variable_index,
        uint32_t raw_bits) = nullptr;
    bool (*write_string_variable)(
        void* context, bool is_global, uint16_t variable_index,
        const uint8_t* bytes, std::size_t width) = nullptr;
    bool (*write_number_array)(
        void* context, bool is_global_array, uint16_t array_base,
        int32_t element_index, uint32_t raw_bits) = nullptr;
    bool (*write_string_array)(
        void* context, bool is_global_array, uint16_t array_base,
        int32_t element_index, ScmArrayElementType element_type,
        const uint8_t* bytes, std::size_t width) = nullptr;
};

enum class ScmParameterWriteStatus : uint8_t {
    kOk,
    kInvalidArgument,
    kUnsupportedDestination,
    kValueKindMismatch,
    kInvalidStringWidth,
    kMissingCallback,
    kArrayIndexReadFailed,
    kArrayIndexOutOfRange,
    kVariableWriteFailed,
    kArrayElementWriteFailed
};

// Store a resolved scalar/string value into one decoded writable operand.
// Static literal operands and end-of-arguments markers are not destinations.
ScmParameterWriteStatus WriteScmParameterOperand(
    const ScmParameterOperand* destination,
    const ScmParameterValue* value,
    const ScmParameterWriteAccess* access);

}  // namespace scm_vm
}  // namespace cleomod
