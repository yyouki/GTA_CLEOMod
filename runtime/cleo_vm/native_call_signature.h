#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cleomod {
namespace scm_vm {

enum class NativeArgumentKind : uint8_t {
    kI32,
    kF32,
    kPointer
};

// Preserves the exact order in which 0DDE consumes script parameters.
enum class NativeCallTokenKind : uint8_t {
    kI32,
    kF32,
    kPointer,
    kResultI32,
    kResultF32
};

enum class NativeResultSinkKind : uint8_t {
    kNone,
    kI32,
    kF32
};

struct NativeCallSignature {
    std::vector<NativeArgumentKind> arguments;
    std::vector<NativeCallTokenKind> tokens;
    NativeResultSinkKind result_sink = NativeResultSinkKind::kNone;
    std::size_t encoded_size = 0;
};

enum class SignatureDecodeStatus : uint8_t {
    kOk,
    kInvalidInput,
    kInvalidMaximumArguments,
    kTruncatedField,
    kMissingTerminator,
    kInvalidToken,
    kTooManyArguments,
    kDuplicateResultSink
};

struct SignatureDecodeResult {
    SignatureDecodeStatus status = SignatureDecodeStatus::kInvalidInput;
    NativeCallSignature signature;
    std::size_t next_offset = 0;
};

// Decodes the 8-byte token grammar used by CLEO Android opcode 0DDE.
// Recognized tokens: i, f, ref, resi and resf. The zero byte terminates
// the list. Parameter values and native variable pointers are resolved later
// by a game-specific adapter, never by this bytecode-only parser.
SignatureDecodeResult DecodeLegacyNativeCallSignature(
    const uint8_t* bytecode,
    std::size_t bytecode_size,
    std::size_t initial_offset,
    std::size_t maximum_arguments = 32U);

}  // namespace scm_vm
}  // namespace cleomod
