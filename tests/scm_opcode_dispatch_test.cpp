#include "runtime/arm64/gtasa210_opcode_ids.h"
#include "runtime/cleo_vm/scm_opcode_dispatch.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>

#define CHECK(condition)                                                  \
    do {                                                                  \
        if (!(condition)) {                                               \
            std::fprintf(stderr, "CHECK failed %s:%d: %s\n", __FILE__,  \
                         __LINE__, #condition);                           \
            std::abort();                                                 \
        }                                                                 \
    } while (false)

namespace {
using cleomod::scm_vm::DispatchScmOpcodeOrFallback;
namespace gta = cleomod::arm64::gtasa210;

struct FakeScript {
    unsigned char* m_pCurrentIP;
    unsigned char m_bNotFlag;
};

struct Observation {
    int handler_calls = 0;
    int original_calls = 0;
    std::uint16_t handler_opcode = 0;
    unsigned char* handler_ip = nullptr;
    unsigned char handler_not_flag = 0xEE;
    unsigned char* original_ip = nullptr;
    unsigned char original_not_flag = 0xEE;
};
constexpr std::int8_t kOriginalResult = 42;

template <typename HandlerBody>
std::int8_t Run(FakeScript& script, std::uint16_t raw_opcode,
                Observation& seen, HandlerBody&& body) {
    return DispatchScmOpcodeOrFallback(
        script, raw_opcode, gta::IsHandledOpcode,
        [&](FakeScript& s, std::uint16_t opcode, std::int8_t* result) {
            ++seen.handler_calls;
            seen.handler_opcode = opcode;
            seen.handler_ip = s.m_pCurrentIP;
            seen.handler_not_flag = s.m_bNotFlag;
            return body(s, result);
        },
        [&](FakeScript& s) {
            ++seen.original_calls;
            seen.original_ip = s.m_pCurrentIP;
            seen.original_not_flag = s.m_bNotFlag;
            return kOriginalResult;
        });
}

auto Declines() { return [](FakeScript&, std::int8_t*) { return false; }; }

void NotOfferedOpcodeIsUntouched() {
    unsigned char code[16] = {};
    for (std::uint16_t raw : {std::uint16_t{0x0001}, std::uint16_t{0x8001},
                              std::uint16_t{0x0AC5}, std::uint16_t{0x0AC7},
                              std::uint16_t{0x0DDF}, std::uint16_t{0x0DD0},
                              std::uint16_t{0xFFFF}}) {
        for (unsigned char previous : {0, 1}) {
            FakeScript script{code + 4, previous};
            Observation seen;
            CHECK(Run(script, raw, seen, Declines()) == kOriginalResult);
            CHECK(seen.handler_calls == 0);
            CHECK(seen.original_calls == 1);
            CHECK(seen.original_ip == code + 4);
            CHECK(seen.original_not_flag == previous);
            CHECK(script.m_pCurrentIP == code + 4);
            CHECK(script.m_bNotFlag == previous);
        }
    }
}

void DeclinedOpcodeRestoresIpAndPreviousNotFlagBeforeOriginal() {
    unsigned char code[16] = {};
    struct Case { std::uint16_t raw; unsigned char previous; unsigned char expected_handler_not; };
    for (const Case c : {Case{0x0AC6, 0, 0}, Case{0x0AC6, 1, 0},
                         Case{0x8AC6, 0, 1}, Case{0x8AC6, 1, 1},
                         Case{0x8DDE, 0, 1}, Case{0x0DD3, 1, 0}}) {
        FakeScript script{code + 4, c.previous};
        Observation seen;
        CHECK(Run(script, c.raw, seen, Declines()) == kOriginalResult);
        CHECK(seen.handler_calls == 1);
        CHECK(seen.handler_opcode == (c.raw & 0x7FFFU));
        CHECK(seen.handler_ip == code + 6);
        CHECK(seen.handler_not_flag == c.expected_handler_not);
        CHECK(seen.original_calls == 1);
        CHECK(seen.original_ip == code + 4);
        CHECK(seen.original_not_flag == c.previous);
        CHECK(script.m_pCurrentIP == code + 4);
        CHECK(script.m_bNotFlag == c.previous);
    }
}

void DeclinedHandlerThatMovedStateStillRestores() {
    unsigned char code[16] = {};
    FakeScript script{code + 4, 1};
    Observation seen;
    const std::int8_t result = Run(script, 0x0DD2, seen,
        [&](FakeScript& s, std::int8_t* out) {
            s.m_pCurrentIP = code + 12;
            s.m_bNotFlag = 1;
            *out = 99;
            return false;
        });
    CHECK(result == kOriginalResult);
    CHECK(seen.original_ip == code + 4);
    CHECK(seen.original_not_flag == 1);
}

void HandledOpcodeKeepsHandlerStateAndResult() {
    unsigned char code[16] = {};
    struct Case { std::uint16_t raw; unsigned char previous; unsigned char expected_not; std::int8_t handler_result; };
    for (const Case c : {Case{0x0AC6, 0, 0, 0}, Case{0x0AC6, 1, 0, 0},
                         Case{0x8AC6, 0, 1, 0}, Case{0x0DDE, 0, 0, 1},
                         Case{0x8DD6, 1, 1, 1}}) {
        FakeScript script{code + 4, c.previous};
        Observation seen;
        const std::int8_t result = Run(script, c.raw, seen,
            [&](FakeScript& s, std::int8_t* out) {
                s.m_pCurrentIP += 3;
                *out = c.handler_result;
                return true;
            });
        CHECK(result == c.handler_result);
        CHECK(seen.handler_ip == code + 6);
        CHECK(seen.original_calls == 0);
        CHECK(script.m_pCurrentIP == code + 9);
        CHECK(script.m_bNotFlag == c.expected_not);
    }
}

void HandlerThatWritesNothingStillConsumesOpcodeWord() {
    unsigned char code[16] = {};
    FakeScript script{code + 4, 0};
    Observation seen;
    CHECK(Run(script, 0x0DD5, seen,
              [](FakeScript&, std::int8_t*) { return true; }) == 0);
    CHECK(script.m_pCurrentIP == code + 6);
}

void ConsecutiveCommandsDoNotLeakState() {
    unsigned char code[32] = {};
    FakeScript script{code + 4, 0};
    Observation first;
    CHECK(Run(script, 0x8AC6, first, [](FakeScript& s, std::int8_t*) {
        s.m_pCurrentIP += 5;
        return true;
    }) == 0);
    CHECK(script.m_pCurrentIP == code + 11);
    CHECK(script.m_bNotFlag == 1);
    Observation second;
    CHECK(Run(script, 0x0001, second, Declines()) == kOriginalResult);
    CHECK(second.original_ip == code + 11);
    CHECK(second.original_not_flag == 1);
    Observation third;
    CHECK(Run(script, 0x0AC6, third, [](FakeScript&, std::int8_t*) { return true; }) == 0);
    CHECK(script.m_bNotFlag == 0);
    CHECK(script.m_pCurrentIP == code + 13);
}

void OfferedSetIsExactlyTheDispatchedOpcodes() {
    const std::uint16_t expected[] = {0x0AC6, 0x0DD1, 0x0DD2, 0x0DD3,
        0x0DD4, 0x0DD5, 0x0DD6, 0x0DD7, 0x0DD8, 0x0DD9, 0x0DDA,
        0x0DDB, 0x0DDC, 0x0DDD, 0x0DDE};
    unsigned char code[8] = {};
    for (std::uint32_t raw = 0; raw <= 0xFFFFU; ++raw) {
        bool in_expected = false;
        for (std::uint16_t value : expected) in_expected = in_expected || value == (raw & 0x7FFFU);
        FakeScript script{code + 2, 0};
        Observation seen;
        Run(script, static_cast<std::uint16_t>(raw), seen, Declines());
        CHECK((seen.handler_calls == 1) == in_expected);
        CHECK(seen.original_calls == 1);
        CHECK(script.m_pCurrentIP == code + 2);
    }
}
}  // namespace

int main() {
    NotOfferedOpcodeIsUntouched();
    DeclinedOpcodeRestoresIpAndPreviousNotFlagBeforeOriginal();
    DeclinedHandlerThatMovedStateStillRestores();
    HandledOpcodeKeepsHandlerStateAndResult();
    HandlerThatWritesNothingStillConsumesOpcodeWord();
    ConsecutiveCommandsDoNotLeakState();
    OfferedSetIsExactlyTheDispatchedOpcodes();
    return 0;
}
