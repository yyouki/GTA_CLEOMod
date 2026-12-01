#include "native_call_signature.h"

#include "../cleo_vm/bytecode_cursor.h"

#include <string>
#include <utility>

namespace cleomod {
namespace scm_vm {
namespace {

char AsciiLower(char value) {
    if (value >= 'A' && value <= 'Z') {
        return static_cast<char>(value - 'A' + 'a');
    }
    return value;
}

void NormalizeToken(std::string* token) {
    for (char& value : *token) {
        value = AsciiLower(value);
    }
}

SignatureDecodeResult Failure(
    SignatureDecodeStatus status,
    std::size_t initial_offset) {
    SignatureDecodeResult result;
    result.status = status;
    result.next_offset = initial_offset;
    return result;
}

}  // namespace

SignatureDecodeResult DecodeLegacyNativeCallSignature(
    const uint8_t* bytecode,
    std::size_t bytecode_size,
    std::size_t initial_offset,
    std::size_t maximum_arguments) {
    if (bytecode == nullptr || initial_offset > bytecode_size) {
        return Failure(SignatureDecodeStatus::kInvalidInput,
                       initial_offset);
    }
    if (maximum_arguments == 0U) {
        return Failure(SignatureDecodeStatus::kInvalidMaximumArguments,
                       initial_offset);
    }

    NativeCallSignature decoded;
    std::size_t offset = initial_offset;

    while (offset < bytecode_size) {
        // The upstream parser checks a zero byte before reading another token.
        if (bytecode[offset] == 0U) {
            ++offset;
            decoded.encoded_size = offset - initial_offset;

            SignatureDecodeResult result;
            result.status = SignatureDecodeStatus::kOk;
            result.signature = std::move(decoded);
            result.next_offset = offset;
            return result;
        }

        BytecodeCursor cursor(bytecode, bytecode_size, offset);
        std::string token;
        const BytecodeReadStatus read_status =
            cursor.ReadFixed8String(&token);
        if (read_status == BytecodeReadStatus::kOutOfBounds) {
            return Failure(SignatureDecodeStatus::kTruncatedField,
                           initial_offset);
        }
        if (read_status != BytecodeReadStatus::kOk) {
            return Failure(SignatureDecodeStatus::kInvalidToken,
                           initial_offset);
        }

        NormalizeToken(&token);
        offset = cursor.position();

        if (token == "i") {
            if (decoded.arguments.size() >= maximum_arguments) {
                return Failure(SignatureDecodeStatus::kTooManyArguments,
                               initial_offset);
            }
            decoded.arguments.push_back(NativeArgumentKind::kI32);
            decoded.tokens.push_back(NativeCallTokenKind::kI32);
        } else if (token == "f") {
            if (decoded.arguments.size() >= maximum_arguments) {
                return Failure(SignatureDecodeStatus::kTooManyArguments,
                               initial_offset);
            }
            decoded.arguments.push_back(NativeArgumentKind::kF32);
            decoded.tokens.push_back(NativeCallTokenKind::kF32);
        } else if (token == "ref") {
            if (decoded.arguments.size() >= maximum_arguments) {
                return Failure(SignatureDecodeStatus::kTooManyArguments,
                               initial_offset);
            }
            decoded.arguments.push_back(NativeArgumentKind::kPointer);
            decoded.tokens.push_back(NativeCallTokenKind::kPointer);
        } else if (token == "resi" || token == "resf") {
            if (decoded.result_sink != NativeResultSinkKind::kNone) {
                return Failure(SignatureDecodeStatus::kDuplicateResultSink,
                               initial_offset);
            }
            decoded.result_sink =
                token == "resi" ? NativeResultSinkKind::kI32
                                : NativeResultSinkKind::kF32;
            decoded.tokens.push_back(
                token == "resi" ? NativeCallTokenKind::kResultI32
                                  : NativeCallTokenKind::kResultF32);
        } else {
            return Failure(SignatureDecodeStatus::kInvalidToken,
                           initial_offset);
        }
    }

    return Failure(SignatureDecodeStatus::kMissingTerminator,
                   initial_offset);
}

}  // namespace scm_vm
}  // namespace cleomod
