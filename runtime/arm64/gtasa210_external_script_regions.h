#pragma once

#include "../cleo_vm/scm_bytecode_view.h"

#include <cstddef>
#include <cstdint>

namespace cleomod {
namespace arm64 {
namespace gtasa210 {

constexpr std::size_t kMaxExternalScriptBytecodeRegions = 64U;
constexpr std::size_t kMaxExternalScriptBytecodeRegionBytes =
    16U * 1024U * 1024U;

// Owner IDs are stable caller-defined tokens; unregister removes all regions
// belonging to one owner.
bool RegisterExternalScriptBytecodeRegion(
    const uint8_t* begin, std::size_t size, uint64_t owner) noexcept;
std::size_t UnregisterExternalScriptBytecodeRegions(
    uint64_t owner) noexcept;
std::size_t CopyExternalScriptBytecodeRegions(
    scm_vm::ScmBytecodeRegion* output, std::size_t capacity) noexcept;

}  // namespace gtasa210
}  // namespace arm64
}  // namespace cleomod

extern "C" bool cleomod_arm64_register_external_script_region(
    const void* begin, std::size_t size, uint64_t owner) noexcept;
extern "C" std::size_t cleomod_arm64_unregister_external_script_regions(
    uint64_t owner) noexcept;
