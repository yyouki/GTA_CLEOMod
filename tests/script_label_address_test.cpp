#include "runtime/arm64/script_label_address.h"

#include <cassert>
#include <cstdint>
#include <limits>

int main() {
    uint32_t address = 0xDEADBEEFU;

    assert(cleomod::arm64::gtasa210::EncodeBoundedScriptLabelAddress(
        0x10000000U, 256U, 0, &address));
    assert(address == 0x10000000U);

    assert(cleomod::arm64::gtasa210::EncodeBoundedScriptLabelAddress(
        0x10000000U, 256U, 17, &address));
    assert(address == 0x10000011U);

    // Preserve the legacy custom-script convention for negative offsets.
    assert(cleomod::arm64::gtasa210::EncodeBoundedScriptLabelAddress(
        0x10000000U, 256U, -17, &address));
    assert(address == 0x10000011U);

    address = 0xDEADBEEFU;
    assert(!cleomod::arm64::gtasa210::EncodeBoundedScriptLabelAddress(
        0x10000000U, 256U, 256, &address));
    assert(address == 0xDEADBEEFU);

    assert(!cleomod::arm64::gtasa210::EncodeBoundedScriptLabelAddress(
        0x10000000U, 256U, std::numeric_limits<int32_t>::min(), &address));
    assert(address == 0xDEADBEEFU);

    assert(!cleomod::arm64::gtasa210::EncodeBoundedScriptLabelAddress(
        0xFFFFFFF0U, 32U, 16, &address));
    assert(address == 0xDEADBEEFU);

    assert(!cleomod::arm64::gtasa210::EncodeBoundedScriptLabelAddress(
        0U, 16U, 0, &address));
    assert(!cleomod::arm64::gtasa210::EncodeBoundedScriptLabelAddress(
        0x1000U, 0U, 0, &address));
    assert(!cleomod::arm64::gtasa210::EncodeBoundedScriptLabelAddress(
        0x1000U, 16U, 0, nullptr));
    return 0;
}
