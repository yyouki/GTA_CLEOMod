#pragma once

#include "scm_native_handle_table.h"

namespace cleo {
namespace abi {

// Shared process-wide registry used by the CLEOMod opcode handlers.
ScmNativeHandleTable& NativeHandles();

}  // namespace abi
}  // namespace cleo

#include <cstdio>
#include <cstdint>

namespace cleo {
namespace abi {

// Resolve an opaque FILE* stored as a 32-bit SCM value. ARM32 retains its
// historical pointer representation; AArch64 resolves a typed native token.
inline FILE* ResolveScmFileHandle(int32_t scm_value) noexcept {
#if defined(__aarch64__)
    uintptr_t native_value = 0;
    if (!NativeHandles().Resolve(
            scm_value, NativeHandleKind::kFile, native_value)) {
        return nullptr;
    }
    return reinterpret_cast<FILE*>(native_value);
#else
    return reinterpret_cast<FILE*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(scm_value)));
#endif
}

// Consume a file token before closing the FILE*. AArch64 invalidates the token
// immediately; ARM32 preserves the original pointer-as-SCM behavior.
inline FILE* TakeScmFileHandle(int32_t scm_value) noexcept {
#if defined(__aarch64__)
    uintptr_t native_value = 0;
    if (!NativeHandles().Erase(
            scm_value, NativeHandleKind::kFile, &native_value)) {
        return nullptr;
    }
    return reinterpret_cast<FILE*>(native_value);
#else
    return reinterpret_cast<FILE*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(scm_value)));
#endif
}

}  // namespace abi
}  // namespace cleo
