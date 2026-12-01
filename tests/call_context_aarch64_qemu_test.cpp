#include "runtime/arm64/call_context_aarch64.h"
#include "runtime/scm_native_handle_registry.h"

#include <array>
#include <cassert>
#include <cstdint>

extern "C" void Opcode0DD2_inject(uint32_t* context_words, int32_t function_token);

extern "C" uintptr_t SumContextWords(
    uintptr_t a0,
    uintptr_t a1,
    uintptr_t a2,
    uintptr_t a3,
    uintptr_t a4,
    uintptr_t a5,
    uintptr_t a6,
    uintptr_t a7,
    uintptr_t a8,
    uintptr_t a9,
    uintptr_t a10,
    uintptr_t a11,
    uintptr_t a12,
    uintptr_t a13,
    uintptr_t a14,
    uintptr_t a15,
    uintptr_t a16,
    uintptr_t a17,
    uintptr_t a18,
    uintptr_t a19,
    uintptr_t a20,
    uintptr_t a21,
    uintptr_t a22,
    uintptr_t a23,
    uintptr_t a24,
    uintptr_t a25,
    uintptr_t a26,
    uintptr_t a27,
    uintptr_t a28,
    uintptr_t a29,
    uintptr_t a30,
    uintptr_t a31,
    uintptr_t a32,
    uintptr_t a33,
    uintptr_t a34,
    uintptr_t a35,
    uintptr_t a36,
    uintptr_t a37,
    uintptr_t a38,
    uintptr_t a39,
    uintptr_t a40,
    uintptr_t a41,
    uintptr_t a42,
    uintptr_t a43,
    uintptr_t a44,
    uintptr_t a45,
    uintptr_t a46,
    uintptr_t a47,
    uintptr_t a48,
    uintptr_t a49) {
    return a0 + a1 + a2 + a3 + a4 + a5 + a6 + a7 + a8 + a9 + a10 + a11 + a12 + a13 + a14 + a15 + a16 + a17 + a18 + a19 + a20 + a21 + a22 + a23 + a24 + a25 + a26 + a27 + a28 + a29 + a30 + a31 + a32 + a33 + a34 + a35 + a36 + a37 + a38 + a39 + a40 + a41 + a42 + a43 + a44 + a45 + a46 + a47 + a48 + a49;
}

int main() {
    static_assert(sizeof(void*) == 8U, "QEMU test must run as AArch64");
    std::array<uint32_t, cleomod::arm64::kLegacyCallContextWordCount> context{};
    uintptr_t expected = 0U;
    for (std::size_t index = 0U; index < context.size(); ++index) {
        context[index] = static_cast<uint32_t>(index * 17U + 1U);
        expected += context[index];
    }

    const uintptr_t function_address =
        reinterpret_cast<uintptr_t>(&SumContextWords);
    assert(cleomod::arm64::CallLegacyIntegerContextA64(
        context.data(), function_address) == expected);

    int32_t token = 0;
    assert(cleomod::abi::StoreScmNativeHandle(
        cleomod::abi::NativeHandleKind::kFunction,
        reinterpret_cast<void*>(function_address), token));
    assert(token > 0);
    Opcode0DD2_inject(context.data(), token);
    assert(context[0] == static_cast<uint32_t>(expected));

    context[0] = 0xFFFFFFFFU;
    Opcode0DD2_inject(context.data(), 0);
    assert(context[0] == 0U);
    return 0;
}
