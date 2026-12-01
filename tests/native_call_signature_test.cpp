#include "../runtime/cleo_vm/native_call_signature.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace {

using cleomod::scm_vm::DecodeLegacyNativeCallSignature;
using cleomod::scm_vm::NativeArgumentKind;
using cleomod::scm_vm::NativeCallTokenKind;
using cleomod::scm_vm::NativeResultSinkKind;
using cleomod::scm_vm::SignatureDecodeStatus;

void AppendToken(std::vector<uint8_t>* bytecode, const std::string& token) {
    assert(token.size() < 8U);
    const std::size_t start = bytecode->size();
    bytecode->resize(start + 8U, 0U);
    for (std::size_t index = 0; index < token.size(); ++index) {
        (*bytecode)[start + index] = static_cast<uint8_t>(token[index]);
    }
}

void AppendTerminator(std::vector<uint8_t>* bytecode) {
    bytecode->push_back(0U);
}

void TestMixedArgumentSignatureAndIntegerResultSink() {
    std::vector<uint8_t> bytecode;
    AppendToken(&bytecode, "i");
    AppendToken(&bytecode, "f");
    AppendToken(&bytecode, "ref");
    AppendToken(&bytecode, "resi");
    AppendTerminator(&bytecode);

    const auto result = DecodeLegacyNativeCallSignature(
        bytecode.data(), bytecode.size(), 0U);

    assert(result.status == SignatureDecodeStatus::kOk);
    assert(result.signature.arguments.size() == 3U);
    assert(result.signature.tokens.size() == 4U);
    assert(result.signature.tokens[0] == NativeCallTokenKind::kI32);
    assert(result.signature.tokens[1] == NativeCallTokenKind::kF32);
    assert(result.signature.tokens[2] == NativeCallTokenKind::kPointer);
    assert(result.signature.tokens[3] == NativeCallTokenKind::kResultI32);
    assert(result.signature.arguments[0] == NativeArgumentKind::kI32);
    assert(result.signature.arguments[1] == NativeArgumentKind::kF32);
    assert(result.signature.arguments[2] == NativeArgumentKind::kPointer);
    assert(result.signature.result_sink == NativeResultSinkKind::kI32);
    assert(result.signature.encoded_size == bytecode.size());
    assert(result.next_offset == bytecode.size());
}

void TestCaseInsensitiveTokensAndFloatResultSink() {
    std::vector<uint8_t> bytecode;
    AppendToken(&bytecode, "I");
    AppendToken(&bytecode, "F");
    AppendToken(&bytecode, "REF");
    AppendToken(&bytecode, "RESF");
    AppendTerminator(&bytecode);

    const auto result = DecodeLegacyNativeCallSignature(
        bytecode.data(), bytecode.size(), 0U);

    assert(result.status == SignatureDecodeStatus::kOk);
    assert(result.signature.arguments.size() == 3U);
    assert(result.signature.result_sink == NativeResultSinkKind::kF32);
}

void TestResultSinkTokenPositionIsPreserved() {
    std::vector<uint8_t> bytecode;
    AppendToken(&bytecode, "i");
    AppendToken(&bytecode, "resi");
    AppendToken(&bytecode, "f");
    AppendTerminator(&bytecode);

    const auto result = DecodeLegacyNativeCallSignature(
        bytecode.data(), bytecode.size(), 0U);
    assert(result.status == SignatureDecodeStatus::kOk);
    assert(result.signature.arguments.size() == 2U);
    assert(result.signature.tokens.size() == 3U);
    assert(result.signature.tokens[0] == NativeCallTokenKind::kI32);
    assert(result.signature.tokens[1] == NativeCallTokenKind::kResultI32);
    assert(result.signature.tokens[2] == NativeCallTokenKind::kF32);
}

void TestEmptySignature() {
    const uint8_t bytecode[] = {0U};
    const auto result =
        DecodeLegacyNativeCallSignature(bytecode, sizeof(bytecode), 0U);

    assert(result.status == SignatureDecodeStatus::kOk);
    assert(result.signature.arguments.empty());
    assert(result.signature.result_sink == NativeResultSinkKind::kNone);
    assert(result.next_offset == 1U);
}

void TestNonZeroInitialOffset() {
    std::vector<uint8_t> bytecode = {0xAAU, 0xBBU};
    AppendToken(&bytecode, "i");
    AppendTerminator(&bytecode);

    const auto result =
        DecodeLegacyNativeCallSignature(bytecode.data(), bytecode.size(), 2U);

    assert(result.status == SignatureDecodeStatus::kOk);
    assert(result.signature.arguments.size() == 1U);
    assert(result.signature.encoded_size == 9U);
    assert(result.next_offset == bytecode.size());
}

void TestRejectsUnknownAndMalformedTokens() {
    std::vector<uint8_t> unknown;
    AppendToken(&unknown, "string");
    AppendTerminator(&unknown);
    auto result =
        DecodeLegacyNativeCallSignature(unknown.data(), unknown.size(), 0U);
    assert(result.status == SignatureDecodeStatus::kInvalidToken);
    assert(result.next_offset == 0U);
    assert(result.signature.arguments.empty());

    const uint8_t unterminated_field[] = {
        'i','i','i','i','i','i','i','i', 0U
    };
    result = DecodeLegacyNativeCallSignature(
        unterminated_field, sizeof(unterminated_field), 0U);
    assert(result.status == SignatureDecodeStatus::kInvalidToken);
    assert(result.next_offset == 0U);
}

void TestRejectsDuplicateResultSinks() {
    std::vector<uint8_t> bytecode;
    AppendToken(&bytecode, "resi");
    AppendToken(&bytecode, "resf");
    AppendTerminator(&bytecode);

    const auto result = DecodeLegacyNativeCallSignature(
        bytecode.data(), bytecode.size(), 0U);
    assert(result.status == SignatureDecodeStatus::kDuplicateResultSink);
    assert(result.next_offset == 0U);
    assert(result.signature.result_sink == NativeResultSinkKind::kNone);
}

void TestRejectsTooManyArguments() {
    std::vector<uint8_t> bytecode;
    AppendToken(&bytecode, "i");
    AppendToken(&bytecode, "f");
    AppendTerminator(&bytecode);

    const auto result =
        DecodeLegacyNativeCallSignature(bytecode.data(), bytecode.size(), 0U, 1U);
    assert(result.status == SignatureDecodeStatus::kTooManyArguments);
    assert(result.next_offset == 0U);
}

void TestRejectsTruncationAndMissingTerminator() {
    const uint8_t truncated_field[] = {'r', 'e', 'f'};
    auto result = DecodeLegacyNativeCallSignature(
        truncated_field, sizeof(truncated_field), 0U);
    assert(result.status == SignatureDecodeStatus::kTruncatedField);
    assert(result.next_offset == 0U);

    std::vector<uint8_t> missing_terminator;
    AppendToken(&missing_terminator, "i");
    result = DecodeLegacyNativeCallSignature(
        missing_terminator.data(), missing_terminator.size(), 0U);
    assert(result.status == SignatureDecodeStatus::kMissingTerminator);
    assert(result.next_offset == 0U);
}

void TestRejectsInvalidInput() {
    const uint8_t bytecode[] = {0U};

    auto result =
        DecodeLegacyNativeCallSignature(nullptr, 1U, 0U);
    assert(result.status == SignatureDecodeStatus::kInvalidInput);

    result = DecodeLegacyNativeCallSignature(
        bytecode, sizeof(bytecode), 2U);
    assert(result.status == SignatureDecodeStatus::kInvalidInput);

    result = DecodeLegacyNativeCallSignature(
        bytecode, sizeof(bytecode), 0U, 0U);
    assert(result.status == SignatureDecodeStatus::kInvalidMaximumArguments);
}

}  // namespace

int main() {
    TestMixedArgumentSignatureAndIntegerResultSink();
    TestCaseInsensitiveTokensAndFloatResultSink();
    TestResultSinkTokenPositionIsPreserved();
    TestEmptySignature();
    TestNonZeroInitialOffset();
    TestRejectsUnknownAndMalformedTokens();
    TestRejectsDuplicateResultSinks();
    TestRejectsTooManyArguments();
    TestRejectsTruncationAndMissingTerminator();
    TestRejectsInvalidInput();
}
