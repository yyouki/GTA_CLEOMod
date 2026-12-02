#pragma once

#include <cstdint>
#include <limits>

namespace cleomod {
namespace arm64 {
namespace gtasa210 {

// Converts the legacy signed label offset into a bounded SCM address.
// CLEO's custom-script convention uses the absolute offset from script start.
inline bool EncodeBoundedScriptLabelAddress(
    uint32_t scm_base,
    uint32_t script_size,
    int32_t signed_offset,
    uint32_t* scm_address) noexcept {
    if (scm_address == nullptr || scm_base == 0U || script_size == 0U) {
        return false;
    }

    // Widen before negation so INT32_MIN is handled without signed overflow.
    const int64_t widened = static_cast<int64_t>(signed_offset);
    const uint64_t relative = static_cast<uint64_t>(
        widened < 0 ? -widened : widened);
    if (relative >= script_size) return false;

    const uint64_t encoded = static_cast<uint64_t>(scm_base) + relative;
    if (encoded > std::numeric_limits<uint32_t>::max()) return false;

    *scm_address = static_cast<uint32_t>(encoded);
    return true;
}

}  // namespace gtasa210
}  // namespace arm64
}  // namespace cleomod
