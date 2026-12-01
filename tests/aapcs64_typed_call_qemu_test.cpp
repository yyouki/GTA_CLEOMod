#include "../runtime/arm64/aapcs64_argument_marshalling.h"

#include <cassert>
#include <cstdint>
#include <cstring>

namespace {

uint32_t FloatBits(float value) {
    uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

uint32_t Mix(uint32_t hash, uint32_t value) {
    return (hash ^ value) * 16777619U;
}

cleo_arm64_native_argument_v1 MakeI32(int32_t value) {
    cleo_arm64_native_argument_v1 argument = {};
    argument.kind = CLEO_ARM64_ARGUMENT_I32;
    argument.value.i32 = value;
    return argument;
}

cleo_arm64_native_argument_v1 MakeF32(float value) {
    cleo_arm64_native_argument_v1 argument = {};
    argument.kind = CLEO_ARM64_ARGUMENT_F32;
    argument.value.f32 = value;
    return argument;
}

cleo_arm64_native_argument_v1 MakePointer(uintptr_t value) {
    cleo_arm64_native_argument_v1 argument = {};
    argument.kind = CLEO_ARM64_ARGUMENT_POINTER;
    argument.value.pointer = value;
    return argument;
}

}  // namespace

/*
 * Alternating arguments force the independent GPR and FP register banks to
 * fill separately, then place spilled values in source order on the stack.
 */
extern "C" uint32_t Aapcs64MixedArgumentsTarget(
    int32_t i0, float f0, int32_t i1, float f1,
    int32_t i2, float f2, int32_t i3, float f3,
    int32_t i4, float f4, int32_t i5, float f5,
    int32_t i6, float f6, int32_t i7, float f7,
    int32_t i8, float f8, int32_t i9, float f9) {
    uint32_t hash = 2166136261U;
#define MIX_PAIR(index)                         \
    hash = Mix(hash, static_cast<uint32_t>(i##index)); \
    hash = Mix(hash, FloatBits(f##index))
    MIX_PAIR(0);
    MIX_PAIR(1);
    MIX_PAIR(2);
    MIX_PAIR(3);
    MIX_PAIR(4);
    MIX_PAIR(5);
    MIX_PAIR(6);
    MIX_PAIR(7);
    MIX_PAIR(8);
    MIX_PAIR(9);
#undef MIX_PAIR
    return hash;
}

extern "C" float Aapcs64FloatStackTarget(
    float f0, float f1, float f2, float f3, float f4,
    float f5, float f6, float f7, float f8, float f9) {
    return f0 + f1 + f2 + f3 + f4 + f5 + f6 + f7 + f8 + f9;
}

extern "C" const void* Aapcs64PointerIdentityTarget(const void* value) {
    return value;
}

extern "C" const void* Aapcs64LastPointerArgumentTarget(
    const void* a0, const void* a1, const void* a2,
    const void* a3, const void* a4, const void* a5,
    const void* a6, const void* a7, const void* a8) {
    (void)a0;
    (void)a1;
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;
    (void)a6;
    (void)a7;
    return a8;
}

extern "C" uint32_t Aapcs64SingleStackSlotTarget(
    uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4,
    uint32_t a5, uint32_t a6, uint32_t a7, uint32_t a8) {
    uintptr_t stack_pointer = 0;
    asm volatile("mov %0, sp" : "=r"(stack_pointer));
    const uint32_t sum =
        a0 + a1 + a2 + a3 + a4 + a5 + a6 + a7 + a8;
    return (stack_pointer & 0x0FU) == 0U ? sum : 0U;
}

extern "C" int32_t Aapcs64NegativeResultTarget() {
    return -123456789;
}

extern "C" uint32_t Aapcs64IgnoredResultTarget() {
    return 0xA5B6C7D8U;
}

void TestMixedRegisterBanksAndStackArguments() {
    cleo_arm64_native_argument_v1 arguments[20] = {};
    uint32_t expected_hash = 2166136261U;

    for (uint32_t index = 0; index < 10; ++index) {
        const int32_t integer_value =
            static_cast<int32_t>(0x10203040U + index * 17U);
        const float float_value = static_cast<float>(index) + 0.25F;
        arguments[index * 2] = MakeI32(integer_value);
        arguments[index * 2 + 1] = MakeF32(float_value);

        expected_hash = Mix(
            expected_hash, static_cast<uint32_t>(integer_value));
        expected_hash = Mix(expected_hash, FloatBits(float_value));
    }

    cleo_arm64_native_result_v1 result = {};
    result.kind = CLEO_ARM64_ARGUMENT_U32;
    const auto status = cleomod::arm64::CallAapcs64TypedNative(
        reinterpret_cast<uintptr_t>(&Aapcs64MixedArgumentsTarget),
        arguments, 20, &result);

    assert(status == cleomod::arm64::Aapcs64CallStatus::kOk);
    assert(result.value.u32 == expected_hash);
}

void TestFloatingPointStackArgumentsAndReturn() {
    cleo_arm64_native_argument_v1 arguments[10] = {};
    float expected_sum = 0.0F;

    for (uint32_t index = 0; index < 10; ++index) {
        const float value = static_cast<float>(index) + 0.25F;
        arguments[index] = MakeF32(value);
        expected_sum += value;
    }

    cleo_arm64_native_result_v1 result = {};
    result.kind = CLEO_ARM64_ARGUMENT_F32;
    const auto status = cleomod::arm64::CallAapcs64TypedNative(
        reinterpret_cast<uintptr_t>(&Aapcs64FloatStackTarget),
        arguments, 10, &result);

    assert(status == cleomod::arm64::Aapcs64CallStatus::kOk);
    assert(result.value.f32 == expected_sum);
}

void TestSingleOverflowSlotKeepsStackAligned() {
    cleo_arm64_native_argument_v1 arguments[9] = {};
    uint32_t expected_sum = 0;

    for (uint32_t index = 0; index < 9; ++index) {
        const uint32_t value = index + 1U;
        arguments[index] = MakeI32(static_cast<int32_t>(value));
        expected_sum += value;
    }

    cleo_arm64_native_result_v1 result = {};
    result.kind = CLEO_ARM64_ARGUMENT_U32;
    const auto status = cleomod::arm64::CallAapcs64TypedNative(
        reinterpret_cast<uintptr_t>(&Aapcs64SingleStackSlotTarget),
        arguments, 9, &result);

    assert(status == cleomod::arm64::Aapcs64CallStatus::kOk);
    assert(result.value.u32 == expected_sum);
}

void TestNativePointerRoundTrip() {
    uint64_t payload[2] = {
        0x1122334455667788ULL,
        0x99AABBCCDDEEFF00ULL
    };
    const uintptr_t pointer = reinterpret_cast<uintptr_t>(payload);
    assert(pointer > UINT32_MAX);

    const auto argument = MakePointer(pointer);
    cleo_arm64_native_result_v1 result = {};
    result.kind = CLEO_ARM64_ARGUMENT_POINTER;
    const auto status = cleomod::arm64::CallAapcs64TypedNative(
        reinterpret_cast<uintptr_t>(&Aapcs64PointerIdentityTarget),
        &argument, 1, &result);

    assert(status == cleomod::arm64::Aapcs64CallStatus::kOk);
    assert(result.value.pointer == pointer);
}

void TestPointerSpillRetainsFullWidth() {
    uint64_t payloads[9][2] = {};
    cleo_arm64_native_argument_v1 arguments[9] = {};

    for (uint32_t index = 0; index < 9; ++index) {
        payloads[index][0] = 0x1122334455667788ULL + index;
        payloads[index][1] = 0x99AABBCCDDEEFF00ULL + index;
        const uintptr_t address =
            reinterpret_cast<uintptr_t>(payloads[index]);
        assert(address > UINT32_MAX);
        arguments[index] = MakePointer(address);
    }

    cleo_arm64_native_result_v1 result = {};
    result.kind = CLEO_ARM64_ARGUMENT_POINTER;
    const auto status = cleomod::arm64::CallAapcs64TypedNative(
        reinterpret_cast<uintptr_t>(&Aapcs64LastPointerArgumentTarget),
        arguments, 9, &result);

    assert(status == cleomod::arm64::Aapcs64CallStatus::kOk);
    assert(result.value.pointer ==
           reinterpret_cast<uintptr_t>(payloads[8]));
}

void TestIntegerReturnAndIgnoredReturn() {
    cleo_arm64_native_result_v1 result = {};
    result.kind = CLEO_ARM64_ARGUMENT_I32;
    auto status = cleomod::arm64::CallAapcs64TypedNative(
        reinterpret_cast<uintptr_t>(&Aapcs64NegativeResultTarget),
        nullptr, 0, &result);
    assert(status == cleomod::arm64::Aapcs64CallStatus::kOk);
    assert(result.value.i32 == -123456789);

    status = cleomod::arm64::CallAapcs64TypedNative(
        reinterpret_cast<uintptr_t>(&Aapcs64IgnoredResultTarget),
        nullptr, 0, nullptr);
    assert(status == cleomod::arm64::Aapcs64CallStatus::kOk);
}

void TestRejectsInvalidCallsBeforeBranching() {
    assert(cleomod::arm64::CallAapcs64TypedNative(
               0, nullptr, 0, nullptr) ==
           cleomod::arm64::Aapcs64CallStatus::kInvalidFunction);

    auto argument = MakeI32(1);
    argument.reserved = 1;
    assert(cleomod::arm64::CallAapcs64TypedNative(
               reinterpret_cast<uintptr_t>(&Aapcs64IgnoredResultTarget),
               &argument, 1, nullptr) ==
           cleomod::arm64::Aapcs64CallStatus::kInvalidArguments);

    argument = MakeI32(1);
    cleo_arm64_native_result_v1 invalid_result = {};
    invalid_result.kind = 99;
    assert(cleomod::arm64::CallAapcs64TypedNative(
               reinterpret_cast<uintptr_t>(&Aapcs64IgnoredResultTarget),
               &argument, 1, &invalid_result) ==
           cleomod::arm64::Aapcs64CallStatus::kInvalidResultKind);
}

int main() {
    TestMixedRegisterBanksAndStackArguments();
    TestFloatingPointStackArgumentsAndReturn();
    TestSingleOverflowSlotKeepsStackAligned();
    TestNativePointerRoundTrip();
    TestPointerSpillRetainsFullWidth();
    TestIntegerReturnAndIgnoredReturn();
    TestRejectsInvalidCallsBeforeBranching();
}
