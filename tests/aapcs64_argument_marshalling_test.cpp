#include "../runtime/arm64/aapcs64_argument_marshalling.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {

cleo_arm64_native_argument_v1 MakeArgument(uint32_t kind) {
    cleo_arm64_native_argument_v1 argument = {};
    argument.kind = kind;
    return argument;
}

uint32_t FloatBits(float value) {
    uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

void TestEmptyFrame() {
    cleomod::arm64::Aapcs64CallFrame frame = {};
    assert(cleomod::arm64::BuildAapcs64CallFrame(
               nullptr, 0, &frame) == cleomod::arm64::Aapcs64CallStatus::kOk);
    assert(frame.stack_slot_count == 0);
    for (uint64_t value : frame.gpr) assert(value == 0);
    for (uint32_t value : frame.fpr) assert(value == 0);
}

void TestIndependentRegisterBanksAndStackOrder() {
    std::vector<cleo_arm64_native_argument_v1> args;
    args.reserve(50);
    for (uint32_t i = 0; i < 25; ++i) {
        auto integer = MakeArgument(CLEO_ARM64_ARGUMENT_I32);
        integer.value.i32 = static_cast<int32_t>(1000 + i);
        args.push_back(integer);

        auto floating = MakeArgument(CLEO_ARM64_ARGUMENT_F32);
        floating.value.f32 = static_cast<float>(i) + 0.25F;
        args.push_back(floating);
    }

    cleomod::arm64::Aapcs64CallFrame frame = {};
    assert(cleomod::arm64::BuildAapcs64CallFrame(
               args.data(), static_cast<uint32_t>(args.size()), &frame) ==
           cleomod::arm64::Aapcs64CallStatus::kOk);
    assert(frame.stack_slot_count == 34);
    for (uint32_t i = 0; i < 8; ++i) {
        assert(frame.gpr[i] == 1000 + i);
        assert(frame.fpr[i] == FloatBits(static_cast<float>(i) + 0.25F));
    }
    for (uint32_t i = 0; i < 17; ++i) {
        assert(frame.stack_slots[i * 2] == 1008 + i);
        assert(frame.stack_slots[i * 2 + 1] ==
               FloatBits(static_cast<float>(i + 8) + 0.25F));
    }
}

void TestIntegerOverflowSlots() {
    std::vector<cleo_arm64_native_argument_v1> args(50);
    for (uint32_t i = 0; i < args.size(); ++i) {
        args[i] = MakeArgument(CLEO_ARM64_ARGUMENT_U32);
        args[i].value.u32 = 0x10000000U + i;
    }

    cleomod::arm64::Aapcs64CallFrame frame = {};
    assert(cleomod::arm64::BuildAapcs64CallFrame(
               args.data(), static_cast<uint32_t>(args.size()), &frame) ==
           cleomod::arm64::Aapcs64CallStatus::kOk);
    assert(frame.stack_slot_count == 42);
    assert(frame.gpr[7] == 0x10000007U);
    assert(frame.stack_slots[0] == 0x10000008U);
    assert(frame.stack_slots[41] == 0x10000031U);
}

void TestFloatingOverflowSlots() {
    std::vector<cleo_arm64_native_argument_v1> args(50);
    for (uint32_t i = 0; i < args.size(); ++i) {
        args[i] = MakeArgument(CLEO_ARM64_ARGUMENT_F32);
        args[i].value.f32 = static_cast<float>(i) + 0.5F;
    }

    cleomod::arm64::Aapcs64CallFrame frame = {};
    assert(cleomod::arm64::BuildAapcs64CallFrame(
               args.data(), static_cast<uint32_t>(args.size()), &frame) ==
           cleomod::arm64::Aapcs64CallStatus::kOk);
    assert(frame.stack_slot_count == 42);
    assert(frame.fpr[7] == FloatBits(7.5F));
    assert(frame.stack_slots[0] == FloatBits(8.5F));
    assert(frame.stack_slots[41] == FloatBits(49.5F));
}

void TestPointerRetainsNativeWidth() {
    constexpr uintptr_t pointer =
        static_cast<uintptr_t>(0x123456789ABCDEF0ULL);
    auto argument = MakeArgument(CLEO_ARM64_ARGUMENT_POINTER);
    argument.value.pointer = pointer;

    cleomod::arm64::Aapcs64CallFrame frame = {};
    assert(cleomod::arm64::BuildAapcs64CallFrame(
               &argument, 1, &frame) == cleomod::arm64::Aapcs64CallStatus::kOk);
    assert(frame.gpr[0] == static_cast<uint64_t>(pointer));
}

void TestRejectsMalformedArguments() {
    cleomod::arm64::Aapcs64CallFrame frame = {};
    assert(cleomod::arm64::BuildAapcs64CallFrame(
               nullptr, 1, &frame) ==
           cleomod::arm64::Aapcs64CallStatus::kInvalidArguments);

    std::vector<cleo_arm64_native_argument_v1> too_many(51);
    assert(cleomod::arm64::BuildAapcs64CallFrame(
               too_many.data(), 51, &frame) ==
           cleomod::arm64::Aapcs64CallStatus::kTooManyArguments);

    auto unknown = MakeArgument(99);
    assert(cleomod::arm64::BuildAapcs64CallFrame(
               &unknown, 1, &frame) ==
           cleomod::arm64::Aapcs64CallStatus::kInvalidArgumentKind);

    auto reserved = MakeArgument(CLEO_ARM64_ARGUMENT_U32);
    reserved.reserved = 1;
    assert(cleomod::arm64::BuildAapcs64CallFrame(
               &reserved, 1, &frame) ==
           cleomod::arm64::Aapcs64CallStatus::kInvalidArguments);

    assert(cleomod::arm64::BuildAapcs64CallFrame(
               nullptr, 0, nullptr) ==
           cleomod::arm64::Aapcs64CallStatus::kInvalidArguments);
}

}  // namespace

int main() {
    TestEmptyFrame();
    TestIndependentRegisterBanksAndStackOrder();
    TestIntegerOverflowSlots();
    TestFloatingOverflowSlots();
    TestPointerRetainsNativeWidth();
    TestRejectsMalformedArguments();
}
