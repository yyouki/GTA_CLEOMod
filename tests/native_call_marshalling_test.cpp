#include "../runtime/cleo_vm/native_call_marshalling.h"
#include "../runtime/arm64/aapcs64_argument_marshalling.h"
#include "../runtime/cleo_vm/native_call_signature.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {

using cleomod::scm_vm::NativeArgumentKind;
using cleomod::scm_vm::NativeCallMarshalStatus;
using cleomod::scm_vm::NativeCallPlan;
using cleomod::scm_vm::NativeCallSignature;
using cleomod::scm_vm::NativeResultSinkKind;
using cleomod::scm_vm::PrepareLegacyNativeCall;

uint32_t FloatBits(float value) {
    uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

void AppendToken(std::vector<uint8_t>* bytecode, const char* token) {
    const std::size_t start = bytecode->size();
    bytecode->resize(start + 8U, 0U);
    for (std::size_t index = 0; token[index] != '\0'; ++index) {
        assert(index < 8U);
        (*bytecode)[start + index] = static_cast<uint8_t>(token[index]);
    }
}

void TestDecodedSignatureFlowsIntoTypedPlan() {
    std::vector<uint8_t> bytecode;
    AppendToken(&bytecode, "i");
    AppendToken(&bytecode, "f");
    AppendToken(&bytecode, "ref");
    AppendToken(&bytecode, "resf");
    bytecode.push_back(0U);

    const auto decoded = cleomod::scm_vm::DecodeLegacyNativeCallSignature(
        bytecode.data(), bytecode.size(), 0U);
    assert(decoded.status == cleomod::scm_vm::SignatureDecodeStatus::kOk);

    const uintptr_t reference =
        static_cast<uintptr_t>(0x34567890ABCDEF12ULL);
    const uint64_t raw_values[] = {
        42U, FloatBits(3.5F), static_cast<uint64_t>(reference)};
    NativeCallPlan plan;
    assert(PrepareLegacyNativeCall(
               decoded.signature, raw_values, 3U,
               static_cast<uintptr_t>(0x45678900ABCDEF12ULL), &plan) ==
           NativeCallMarshalStatus::kOk);
    assert(plan.arguments[0].kind == CLEO_ARM64_ARGUMENT_I32);
    assert(plan.arguments[1].kind == CLEO_ARM64_ARGUMENT_F32);
    assert(plan.arguments[2].kind == CLEO_ARM64_ARGUMENT_POINTER);
    assert(plan.result.kind == CLEO_ARM64_ARGUMENT_F32);
    assert(plan.has_result_destination);
}

void TestMixedArgumentsKeepTheirTypesAndWidths() {
    NativeCallSignature signature;
    signature.arguments = {NativeArgumentKind::kI32,
                           NativeArgumentKind::kF32,
                           NativeArgumentKind::kPointer};
    signature.result_sink = NativeResultSinkKind::kI32;

    const uintptr_t native_pointer =
        static_cast<uintptr_t>(0x1234567887654321ULL);
    const uint64_t raw_values[] = {
        0xFFFFFFFFULL,
        FloatBits(1.25F),
        static_cast<uint64_t>(native_pointer)};
    constexpr uintptr_t result_slot =
        static_cast<uintptr_t>(0x23456789ABCDEF01ULL);

    NativeCallPlan plan;
    assert(PrepareLegacyNativeCall(signature, raw_values, 3U, result_slot,
                                   &plan) == NativeCallMarshalStatus::kOk);
    assert(plan.arguments.size() == 3U);
    assert(plan.arguments[0].kind == CLEO_ARM64_ARGUMENT_I32);
    assert(static_cast<uint32_t>(plan.arguments[0].value.i32) == 0xFFFFFFFFU);
    assert(plan.arguments[1].kind == CLEO_ARM64_ARGUMENT_F32);
    assert(plan.arguments[1].value.f32 == 1.25F);
    assert(plan.arguments[2].kind == CLEO_ARM64_ARGUMENT_POINTER);
    assert(plan.arguments[2].value.pointer == native_pointer);
    assert(plan.result.kind == CLEO_ARM64_ARGUMENT_I32);
    assert(plan.has_result_destination);
    assert(plan.result_destination == result_slot);

    // Confirm the prepared types enter independent AAPCS64 register banks.
    cleomod::arm64::Aapcs64CallFrame frame = {};
    assert(cleomod::arm64::BuildAapcs64CallFrame(
               plan.arguments.data(),
               static_cast<uint32_t>(plan.arguments.size()), &frame) ==
           cleomod::arm64::Aapcs64CallStatus::kOk);
    assert(frame.gpr[0] == 0xFFFFFFFFU);
    assert(frame.gpr[1] == static_cast<uint64_t>(native_pointer));
    assert(frame.fpr[0] == FloatBits(1.25F));
}

void TestFloatResultSinkAndNoResultSink() {
    NativeCallSignature floating_result;
    floating_result.arguments = {NativeArgumentKind::kF32};
    floating_result.result_sink = NativeResultSinkKind::kF32;
    const uint64_t raw_value[] = {FloatBits(-2.5F)};
    NativeCallPlan plan;

    assert(PrepareLegacyNativeCall(floating_result, raw_value, 1U,
                                   static_cast<uintptr_t>(0x12345000U),
                                   &plan) == NativeCallMarshalStatus::kOk);
    assert(plan.result.kind == CLEO_ARM64_ARGUMENT_F32);
    assert(plan.arguments[0].value.f32 == -2.5F);

    NativeCallSignature no_result;
    no_result.arguments = {NativeArgumentKind::kI32};
    assert(PrepareLegacyNativeCall(no_result, raw_value, 1U, 0U, &plan) ==
           NativeCallMarshalStatus::kOk);
    assert(plan.result.kind == 0U);
    assert(!plan.has_result_destination);
    assert(plan.result_destination == 0U);
}

void TestRejectsNullAndMismatchedInputsTransactionally() {
    NativeCallSignature signature;
    signature.arguments = {NativeArgumentKind::kI32};
    NativeCallPlan plan;
    plan.arguments.resize(2U);

    assert(PrepareLegacyNativeCall(signature, nullptr, 1U, 0U, &plan) ==
           NativeCallMarshalStatus::kInvalidInput);
    assert(plan.arguments.empty());

    const uint64_t value[] = {7U};
    assert(PrepareLegacyNativeCall(signature, value, 0U, 0U, &plan) ==
           NativeCallMarshalStatus::kArgumentCountMismatch);
    assert(plan.arguments.empty());

    assert(PrepareLegacyNativeCall(signature, value, 1U, 1U, &plan) ==
           NativeCallMarshalStatus::kUnexpectedResultDestination);
    assert(plan.arguments.empty());

    assert(PrepareLegacyNativeCall(signature, value, 1U, 0U, nullptr) ==
           NativeCallMarshalStatus::kInvalidInput);
}

void TestRejectsInvalidReferenceAndResultDestination() {
    NativeCallSignature reference;
    reference.arguments = {NativeArgumentKind::kPointer};
    NativeCallPlan plan;
    const uint64_t null_pointer[] = {0U};
    assert(PrepareLegacyNativeCall(reference, null_pointer, 1U, 0U, &plan) ==
           NativeCallMarshalStatus::kNullReference);

    NativeCallSignature integer_result;
    integer_result.result_sink = NativeResultSinkKind::kI32;
    assert(PrepareLegacyNativeCall(integer_result, nullptr, 0U, 0U, &plan) ==
           NativeCallMarshalStatus::kMissingResultDestination);

    integer_result.result_sink = static_cast<NativeResultSinkKind>(99U);
    assert(PrepareLegacyNativeCall(integer_result, nullptr, 0U, 1U, &plan) ==
           NativeCallMarshalStatus::kInvalidArgumentKind);
}

void TestRejectsUnknownArgumentKindAndTooManyArguments() {
    NativeCallPlan plan;
    NativeCallSignature invalid;
    invalid.arguments = {static_cast<NativeArgumentKind>(99U)};
    const uint64_t value[] = {1U};
    assert(PrepareLegacyNativeCall(invalid, value, 1U, 0U, &plan) ==
           NativeCallMarshalStatus::kInvalidArgumentKind);

    NativeCallSignature too_many;
    too_many.arguments.resize(
        cleomod::arm64::kAapcs64MaximumArgumentCount + 1U,
        NativeArgumentKind::kI32);
    std::vector<uint64_t> raw(too_many.arguments.size(), 0U);
    assert(PrepareLegacyNativeCall(too_many, raw.data(), raw.size(), 0U,
                                   &plan) ==
           NativeCallMarshalStatus::kTooManyArguments);
}

}  // namespace

int main() {
    TestDecodedSignatureFlowsIntoTypedPlan();
    TestMixedArgumentsKeepTheirTypesAndWidths();
    TestFloatResultSinkAndNoResultSink();
    TestRejectsNullAndMismatchedInputsTransactionally();
    TestRejectsInvalidReferenceAndResultDestination();
    TestRejectsUnknownArgumentKindAndTooManyArguments();
}
