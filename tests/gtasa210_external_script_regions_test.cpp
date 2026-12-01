#include "runtime/arm64/gtasa210_external_script_regions.h"

#include <cassert>
#include <cstdint>

int main() {
    static uint8_t first[256] = {};
    static uint8_t overlapping[32] = {};
    static uint8_t second[128] = {};

    const uint64_t first_owner = 0x101U;
    const uint64_t second_owner = 0x202U;

    assert(!cleomod::arm64::gtasa210::
        RegisterExternalScriptBytecodeRegion(nullptr, 16U, first_owner));
    assert(!cleomod::arm64::gtasa210::
        RegisterExternalScriptBytecodeRegion(first, 0U, first_owner));
    assert(!cleomod::arm64::gtasa210::
        RegisterExternalScriptBytecodeRegion(first, 16U, 0U));
    assert(!cleomod::arm64::gtasa210::
        RegisterExternalScriptBytecodeRegion(
            first, 17U * 1024U * 1024U, first_owner));

    assert(cleomod::arm64::gtasa210::
        RegisterExternalScriptBytecodeRegion(first, sizeof(first), first_owner));
    assert(cleomod::arm64::gtasa210::
        RegisterExternalScriptBytecodeRegion(first, sizeof(first), first_owner));
    assert(!cleomod::arm64::gtasa210::
        RegisterExternalScriptBytecodeRegion(
            first + 64U, sizeof(overlapping), second_owner));

    assert(cleomod::arm64::gtasa210::
        RegisterExternalScriptBytecodeRegion(second, sizeof(second), second_owner));

    cleomod::scm_vm::ScmBytecodeRegion copied[4] = {};
    std::size_t count = cleomod::arm64::gtasa210::
        CopyExternalScriptBytecodeRegions(copied, 4U);
    assert(count == 2U);
    assert(copied[0].begin == first);
    assert(copied[0].size == sizeof(first));
    assert(copied[1].begin == second);
    assert(copied[1].size == sizeof(second));

    assert(cleomod_arm64_unregister_external_script_regions(first_owner) == 1U);
    count = cleomod::arm64::gtasa210::
        CopyExternalScriptBytecodeRegions(copied, 4U);
    assert(count == 1U);
    assert(copied[0].begin == second);

    assert(cleomod_arm64_register_external_script_region(
        first, sizeof(first), first_owner));
    assert(cleomod_arm64_unregister_external_script_regions(first_owner) == 1U);
    assert(cleomod_arm64_unregister_external_script_regions(second_owner) == 1U);
    assert(cleomod_arm64_unregister_external_script_regions(0U) == 0U);
    return 0;
}
