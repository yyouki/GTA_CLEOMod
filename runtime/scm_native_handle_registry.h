#pragma once

#include <cstdint>
#include <stdio.h>

#include "scm_native_handle_table.h"

namespace cleomodmod {
namespace abi {

// Shared process-wide registry used by the CLEOMod opcode handlers.
ScmNativeHandleTable& NativeHandles();

}  // namespace abi
}  // namespace cleomod

namespace cleomodmod {
namespace abi {

// Store an opaque FILE* as a token on AArch64. The force macro allows the
// exact AArch64 handle path to be exercised by host-side tests.
inline bool StoreScmFileHandle(FILE* file, int32_t& scm_value) {
    scm_value = 0;
    if (file == nullptr) {
        return false;
    }
#if defined(__aarch64__) || defined(CLEOMOD_FORCE_NATIVE_SCM_HANDLES)
    return NativeHandles().Insert(
        NativeHandleKind::kFile,
        reinterpret_cast<uintptr_t>(file),
        scm_value);
#else
    scm_value = static_cast<int32_t>(
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(file)));
    return true;
#endif
}

// Resolve an opaque FILE* stored as a 32-bit SCM value. ARM32 retains its
// historical pointer representation; AArch64 resolves a typed native token.
inline FILE* ResolveScmFileHandle(int32_t scm_value) {
#if defined(__aarch64__) || defined(CLEOMOD_FORCE_NATIVE_SCM_HANDLES)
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
inline FILE* TakeScmFileHandle(int32_t scm_value) {
#if defined(__aarch64__) || defined(CLEOMOD_FORCE_NATIVE_SCM_HANDLES)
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
}  // namespace cleomod
