#include "runtime/arm64/gtasa210_game_build_id.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "CHECK failed: %s\\n", #x); std::abort(); } } while (false)

namespace {
void PutU32(std::array<unsigned char, 64>& b, std::size_t p, uint32_t v) {
    b[p] = static_cast<unsigned char>(v & 0xFFU);
    b[p + 1U] = static_cast<unsigned char>((v >> 8U) & 0xFFU);
    b[p + 2U] = static_cast<unsigned char>((v >> 16U) & 0xFFU);
    b[p + 3U] = static_cast<unsigned char>((v >> 24U) & 0xFFU);
}
void TestBuildIdNote() {
    std::array<unsigned char, 64> note{};
    PutU32(note, 0U, 4U);
    PutU32(note, 4U, 8U);
    PutU32(note, 8U, 3U);
    std::memcpy(note.data() + 12U, "GNU\\0", 4U);
    const unsigned char id[] = {0x01U,0x23U,0x45U,0x67U,0x89U,0xABU,0xCDU,0xEFU};
    std::memcpy(note.data() + 16U, id, sizeof(id));
    char output[64] = {};
    CHECK(cleomod::arm64::gtasa210::ExtractGnuBuildIdFromNotes(
        note.data(), 24U, output, sizeof(output)));
    CHECK(std::strcmp(output, "0123456789abcdef") == 0);
    CHECK(!cleomod::arm64::gtasa210::ExtractGnuBuildIdFromNotes(
        note.data(), 20U, output, sizeof(output)));
}
void TestAllowlist() {
    using cleomod::arm64::gtasa210::IsBuildIdAllowed;
    CHECK(IsBuildIdAllowed("0123456789abcdef", "deadbeef;0123456789abcdef"));
    CHECK(IsBuildIdAllowed("ABCDEF", "abcdef;123456"));
    CHECK(!IsBuildIdAllowed("abcdef0", "abcdef;123456"));
    CHECK(!IsBuildIdAllowed("abcdef", ""));
    CHECK(!IsBuildIdAllowed("", "abcdef"));
    CHECK(!IsBuildIdAllowed("abcdef", nullptr));
}
}
int main() { TestBuildIdNote(); TestAllowlist(); return 0; }
