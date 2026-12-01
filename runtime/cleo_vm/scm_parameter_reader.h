#pragma once
#include "scm_parameter_decoder.h"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace cleomod {
namespace scm_vm {

enum class ScmParameterValueKind : uint8_t { kScalar32, kByteString };

// Keep scalar values as raw bits; the consuming opcode decides int vs float.
struct ScmParameterValue {
    ScmParameterType source_type = ScmParameterType::kEndOfArguments;
    ScmParameterValueKind kind = ScmParameterValueKind::kScalar32;
    uint32_t scalar_bits = 0;
    std::vector<uint8_t> bytes;
};

// Game-specific adapters implement these bounded reads; this module never
// dereferences ScriptSpace or a native script pointer directly.
struct ScmParameterReadAccess {
    void* context = nullptr;
    bool (*read_number_variable)(void*, bool, uint16_t, uint32_t*) = nullptr;
    bool (*read_string_variable)(void*, bool, uint16_t, uint8_t*, std::size_t) = nullptr;
    bool (*read_number_array)(void*, bool, uint16_t, int32_t, uint32_t*) = nullptr;
    bool (*read_string_array)(
        void*, bool, uint16_t, int32_t, ScmArrayElementType,
        uint8_t*, std::size_t) = nullptr;
};

enum class ScmParameterResolveStatus : uint8_t {
    kOk, kInvalidArgument, kUnsupportedOperand, kMissingCallback,
    kVariableReadFailed, kArrayIndexReadFailed, kArrayIndexOutOfRange,
    kArrayElementReadFailed
};

ScmParameterResolveStatus ResolveScmParameterOperand(
    const ScmParameterOperand* operand,
    const ScmParameterReadAccess* access,
    ScmParameterValue* output);

}  // namespace scm_vm
}  // namespace cleomod
