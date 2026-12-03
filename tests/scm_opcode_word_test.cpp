#include "runtime/cleo_vm/scm_opcode_word.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>

// Not assert(): these checks must survive -DNDEBUG.
#define CHECK(condition)                                                  \
    do {                                                                  \
        if (!(condition)) {                                               \
            std::fprintf(stderr, "CHECK failed %s:%d: %s\n", __FILE__,    \
                         __LINE__, #condition);                           \
            std::abort();                                                 \
        }                                                                 \
    } while (false)

using cleomod::scm_vm::DecodeScmOpcodeWord;
using cleomod::scm_vm::ScmOpcodeFrame;

int main() {
    static_assert(DecodeScmOpcodeWord(0x0AC6U).opcode == 0x0AC6U, "plain");
    static_assert(!DecodeScmOpcodeWord(0x0AC6U).negated, "plain");
    static_assert(DecodeScmOpcodeWord(0x8AC6U).opcode == 0x0AC6U, "negated");
    static_assert(DecodeScmOpcodeWord(0x8AC6U).negated, "negated");
    static_assert(DecodeScmOpcodeWord(0x80E1U).opcode == 0x00E1U, "key");
    static_assert(DecodeScmOpcodeWord(0x7FFFU).opcode == 0x7FFFU, "max");
    static_assert(!DecodeScmOpcodeWord(0x7FFFU).negated, "max");
    static_assert(DecodeScmOpcodeWord(0xFFFFU).opcode == 0x7FFFU, "all bits");
    static_assert(DecodeScmOpcodeWord(0xFFFFU).negated, "all bits");
    static_assert(DecodeScmOpcodeWord(0x0000U).opcode == 0U, "zero");

    std::uint8_t code[8] = {};
    std::uint8_t* ip = code + 2;

    {
        ScmOpcodeFrame<std::uint8_t> frame(ip);
        CHECK(ip == code + 4);
        frame.Commit();
    }
    CHECK(ip == code + 4);

    {
        ScmOpcodeFrame<std::uint8_t> frame(ip);
        CHECK(ip == code + 6);
    }
    CHECK(ip == code + 4);

    {
        ScmOpcodeFrame<std::uint8_t> frame(ip);
        ip = code + 7;
    }
    CHECK(ip == code + 4);

    {
        ScmOpcodeFrame<std::uint8_t> frame(ip);
        ip = code + 7;
        frame.Commit();
    }
    CHECK(ip == code + 7);

    std::uint8_t* at_end = code + 6;
    {
        ScmOpcodeFrame<std::uint8_t> frame(at_end);
        CHECK(at_end == code + 8);
    }
    CHECK(at_end == code + 6);
    return 0;
}
