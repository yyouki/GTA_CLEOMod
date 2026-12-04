#pragma once

// Opcode numbers handled by the standalone ARM64 module. This header has no PSDK
// or AML dependency so the offered set can be pinned by host tests.

#include <cstdint>

namespace cleomod {
namespace arm64 {
namespace gtasa210 {

constexpr uint16_t kGetLabelAddressOpcode = 0x0AC6U;
constexpr uint16_t kGetFunctionAddressOpcode = 0x0DD1U;
constexpr uint16_t kContextCallOpcode = 0x0DD2U;
constexpr uint16_t kContextSetRegisterOpcode = 0x0DD3U;
constexpr uint16_t kContextGetRegisterOpcode = 0x0DD4U;
constexpr uint16_t kGetPlatformOpcode = 0x0DD5U;
constexpr uint16_t kGetGameVersionOpcode = 0x0DD6U;
constexpr uint16_t kLegacyCallFunctionOpcode = 0x0DDEU;

constexpr bool IsHandledOpcode(uint16_t opcode) noexcept {
    return opcode == kGetLabelAddressOpcode ||
           opcode == kGetFunctionAddressOpcode ||
           (opcode >= kContextCallOpcode && opcode <= kGetGameVersionOpcode) ||
           opcode == kLegacyCallFunctionOpcode;
}

}  // namespace gtasa210
}  // namespace arm64
}  // namespace cleomod
