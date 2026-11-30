#pragma once

#include <cstddef>
#include <cstdint>
#include <stdio.h>

#include "scm_native_handle_table.h"
#include "scm_virtual_address_space.h"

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

// Decode a native pointer value that originated from a 32-bit SCM word.
// AArch64 ABIs may sign-extend negative int32_t addresses when scripts or
// helpers cast those words through intptr_t/void*. Ordinary native pointers
// outside the 32-bit zero/sign-extended forms are never treated as SCM values.
inline bool DecodeScmVirtualAddressPointer(uintptr_t pointer_value,
                                           uint32_t& scm_address) {
    if (pointer_value <= UINT32_MAX) {
        scm_address = static_cast<uint32_t>(pointer_value);
        return true;
    }
#if UINTPTR_MAX > UINT32_MAX
    if ((pointer_value >> 32U) == static_cast<uintptr_t>(UINT32_MAX)) {
        scm_address = static_cast<uint32_t>(pointer_value);
        return true;
    }
#endif
    return false;
}

// Map a native memory range to a pointer-arithmetic-compatible 32-bit SCM
// address. ARM32 preserves the original native-address representation.
inline bool MapScmVirtualAddress(uintptr_t native_base,
                                 size_t size,
                                 uint32_t& scm_address,
                                 uintptr_t owner_native_value = 0) {
    scm_address = 0;
    if (native_base == 0 || size == 0) {
        return false;
    }
#if defined(__aarch64__) || defined(CLEOMOD_FORCE_NATIVE_SCM_HANDLES)
    return VirtualAddresses().Map(
        native_base, size, scm_address, owner_native_value);
#else
    (void)owner_native_value;
    scm_address = static_cast<uint32_t>(native_base);
    return true;
#endif
}

// Translate a native pointer back to its SCM virtual alias when the
// pointer belongs to an explicitly mapped memory range.
inline bool EncodeNativePointerAsScmAddress(uintptr_t native_address,
                                            uint32_t& scm_address,
                                            size_t* bytes_remaining = nullptr) {
#if defined(__aarch64__) || defined(CLEOMOD_FORCE_NATIVE_SCM_HANDLES)
    return VirtualAddresses().Encode(
        native_address, scm_address, bytes_remaining);
#else
    scm_address = static_cast<uint32_t>(native_address);
    if (bytes_remaining != nullptr) {
        *bytes_remaining = 0;
    }
    return native_address != 0;
#endif
}

// Reuse an existing mapping when possible; otherwise allocate a new
// bounded alias and attach it to the supplied owner.
inline bool MapOrEncodeScmVirtualAddress(uintptr_t native_address,
                                         size_t size,
                                         uint32_t& scm_address,
                                         uintptr_t owner_native_value) {
    scm_address = 0;
    if (native_address == 0 || size == 0) {
        return false;
    }

#if defined(__aarch64__) || defined(CLEOMOD_FORCE_NATIVE_SCM_HANDLES)
    size_t remaining = 0;
    if (EncodeNativePointerAsScmAddress(
            native_address, scm_address, &remaining)) {
        return size <= remaining;
    }
    return MapScmVirtualAddress(
        native_address, size, scm_address, owner_native_value);
#else
    (void)owner_native_value;
    return MapScmVirtualAddress(native_address, size, scm_address);
#endif
}

inline bool ResolveScmVirtualAddress(uint32_t scm_address,
                                     uintptr_t& native_address,
                                     size_t* bytes_remaining = nullptr) {
#if defined(__aarch64__) || defined(CLEOMOD_FORCE_NATIVE_SCM_HANDLES)
    return VirtualAddresses().Resolve(
        scm_address, native_address, bytes_remaining);
#else
    native_address = static_cast<uintptr_t>(scm_address);
    if (bytes_remaining != nullptr) {
        *bytes_remaining = 0;
    }
    return scm_address != 0;
#endif
}

inline bool ResolveScmVirtualAddressRange(uint32_t scm_address,
                                          size_t size,
                                          uintptr_t& native_address) {
#if defined(__aarch64__) || defined(CLEOMOD_FORCE_NATIVE_SCM_HANDLES)
    return VirtualAddresses().ResolveRange(
        scm_address, size, native_address);
#else
    native_address = static_cast<uintptr_t>(scm_address);
    return scm_address != 0;
#endif
}

inline size_t UnmapOwnedScmVirtualAddresses(uintptr_t owner_native_value) {
#if defined(__aarch64__) || defined(CLEOMOD_FORCE_NATIVE_SCM_HANDLES)
    return VirtualAddresses().UnmapOwned(owner_native_value);
#else
    (void)owner_native_value;
    return 0;
#endif
}

inline size_t ClearScmVirtualAddresses() {
#if defined(__aarch64__) || defined(CLEOMOD_FORCE_NATIVE_SCM_HANDLES)
    return VirtualAddresses().Clear();
#else
    return 0;
#endif
}

inline bool UnmapScmVirtualAddress(uint32_t scm_base,
                                   uintptr_t& native_base,
                                   size_t* size = nullptr) {
#if defined(__aarch64__) || defined(CLEOMOD_FORCE_NATIVE_SCM_HANDLES)
    return VirtualAddresses().Unmap(scm_base, &native_base, size);
#else
    native_base = static_cast<uintptr_t>(scm_base);
    if (size != nullptr) {
        *size = 0;
    }
    return scm_base != 0;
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
