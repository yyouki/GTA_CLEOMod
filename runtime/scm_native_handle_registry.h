#pragma once

#include <cstdint>
#include <stdio.h>

#include "scm_native_handle_table.h"

namespace cleomod {
namespace abi {

// Shared process-wide registry used by the CLEOMod opcode handlers.
ScmNativeHandleTable& NativeHandles();

}  // namespace abi
}  // namespace cleomod

namespace cleomod {
namespace abi {

// Store a native resource as a typed SCM token on AArch64. ARM32 retains
// its historical pointer-as-SCM representation.
inline bool StoreScmNativeHandle(NativeHandleKind kind,
                                 void* native_handle,
                                 int32_t& scm_value,
                                 void* owner_native_handle = nullptr) {
    scm_value = 0;
    if (kind == NativeHandleKind::kInvalid || native_handle == nullptr) {
        return false;
    }
#if defined(__aarch64__) || defined(CLEOMOD_FORCE_NATIVE_SCM_HANDLES)
    return NativeHandles().Insert(
        kind,
        reinterpret_cast<uintptr_t>(native_handle),
        scm_value,
        reinterpret_cast<uintptr_t>(owner_native_handle));
#else
    (void)owner_native_handle;
    scm_value = static_cast<int32_t>(
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(native_handle)));
    return true;
#endif
}

inline void* ResolveScmNativeHandle(NativeHandleKind kind, int32_t scm_value) {
#if defined(__aarch64__) || defined(CLEOMOD_FORCE_NATIVE_SCM_HANDLES)
    uintptr_t native_value = 0;
    if (!NativeHandles().Resolve(scm_value, kind, native_value)) {
        return nullptr;
    }
    return reinterpret_cast<void*>(native_value);
#else
    if (kind == NativeHandleKind::kInvalid) {
        return nullptr;
    }
    return reinterpret_cast<void*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(scm_value)));
#endif
}

inline void* TakeScmNativeHandle(NativeHandleKind kind, int32_t scm_value) {
#if defined(__aarch64__) || defined(CLEOMOD_FORCE_NATIVE_SCM_HANDLES)
    uintptr_t native_value = 0;
    if (!NativeHandles().Erase(scm_value, kind, &native_value)) {
        return nullptr;
    }
    return reinterpret_cast<void*>(native_value);
#else
    if (kind == NativeHandleKind::kInvalid) {
        return nullptr;
    }
    return reinterpret_cast<void*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(scm_value)));
#endif
}

// Resolve a live SCM handle without an out-of-band kind value. The token's
// encoded kind is still validated against the current slot and generation.
inline bool ResolveScmNativeHandleAny(int32_t scm_value,
                                      uintptr_t& native_value) {
#if defined(__aarch64__) || defined(CLEOMOD_FORCE_NATIVE_SCM_HANDLES)
    return NativeHandles().ResolveAny(scm_value, native_value);
#else
    (void)scm_value;
    (void)native_value;
    return false;
#endif
}

inline bool StoreScmFileHandle(FILE* file, int32_t& scm_value) {
    return StoreScmNativeHandle(NativeHandleKind::kFile, file, scm_value);
}

inline FILE* ResolveScmFileHandle(int32_t scm_value) {
    return static_cast<FILE*>(
        ResolveScmNativeHandle(NativeHandleKind::kFile, scm_value));
}

inline FILE* TakeScmFileHandle(int32_t scm_value) {
    return static_cast<FILE*>(
        TakeScmNativeHandle(NativeHandleKind::kFile, scm_value));
}

}  // namespace abi
}  // namespace cleomod
