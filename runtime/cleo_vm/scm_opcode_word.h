#pragma once

#include <cstddef>
#include <cstdint>

namespace cleomod {
namespace scm_vm {

// An SCM opcode word is 16 bits: bit 15 is the NOT flag, bits 0-14 are the opcode.
// Upstream CLEO-ANDROID treats 0x80E1 as the negated form of 0x00E1 (core.cpp).
constexpr std::size_t kScmOpcodeWordSize = 2U;
constexpr std::uint16_t kScmOpcodeNotFlagMask = 0x8000U;
constexpr std::uint16_t kScmOpcodeValueMask = 0x7FFFU;

struct ScmOpcodeWord {
    std::uint16_t opcode;
    bool negated;
};

constexpr ScmOpcodeWord DecodeScmOpcodeWord(std::uint16_t raw) noexcept {
    return ScmOpcodeWord{
        static_cast<std::uint16_t>(raw & kScmOpcodeValueMask),
        (raw & kScmOpcodeNotFlagMask) != 0U};
}

// Moves a script instruction pointer past the opcode word while a custom opcode
// handler runs, so the handler sees the pointer at its first operand (the same
// contract as upstream's "*p_ip += 2" before custom_opcode()). Unless Commit() is
// called, the pointer is restored to its original value, which is what lets an
// unhandled opcode fall back to the game's own dispatcher unchanged.
//
// Precondition: at least kScmOpcodeWordSize bytes are readable at the pointer.
template <typename Byte>
class ScmOpcodeFrame final {
public:
    explicit ScmOpcodeFrame(Byte*& instruction_pointer) noexcept
        : instruction_pointer_(instruction_pointer),
          original_(instruction_pointer) {
        instruction_pointer_ += kScmOpcodeWordSize;
    }

    ~ScmOpcodeFrame() {
        if (!committed_) {
            instruction_pointer_ = original_;
        }
    }

    ScmOpcodeFrame(const ScmOpcodeFrame&) = delete;
    ScmOpcodeFrame& operator=(const ScmOpcodeFrame&) = delete;

    void Commit() noexcept { committed_ = true; }

private:
    Byte*& instruction_pointer_;
    Byte* original_;
    bool committed_ = false;
};

}  // namespace scm_vm
}  // namespace cleomod
