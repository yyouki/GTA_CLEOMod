#pragma once

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

namespace cleomod {
namespace abi {

// SCM values remain 32-bit. These tags distinguish opaque native resources
// from ordinary numeric variables and from each other.
enum class NativeHandleKind : uint8_t {
    kInvalid = 0,
    kFile = 1,
    kDynamicLibrary = 2,
    kScript = 3,
    kAllocation = 4,
    kFunction = 5,
    kVariable = 6,
    kDirectoryScan = 7
};

// Maps a positive 31-bit SCM token to a process-width native value.
//
// Token layout:
//   bits 30..28: 3-bit resource kind
//   bits 27..16: 12-bit generation
//   bits 15..0 : slot index + 1 (zero is invalid)
//
// A slot is retired instead of wrapping its generation. This prevents a stale
// token from becoming valid again after generation rollover.
class ScmNativeHandleTable final {
public:
    ScmNativeHandleTable() = default;
    ScmNativeHandleTable(const ScmNativeHandleTable&) = delete;
    ScmNativeHandleTable& operator=(const ScmNativeHandleTable&) = delete;

    // Returns false for invalid kinds, null values, or exhausted storage.
    bool Insert(NativeHandleKind kind,
                uintptr_t native_value,
                int32_t& scm_value,
                uintptr_t owner_native_value = 0);

    // Resolves only a live token with the exact expected resource kind.
    bool Resolve(int32_t scm_value,
                 NativeHandleKind expected_kind,
                 uintptr_t& native_value) const;

    // Resolves a live token using the resource kind encoded in the token.
    bool ResolveAny(int32_t scm_value, uintptr_t& native_value) const;

    // Invalidates the token and optionally returns its native value.
    bool Erase(int32_t scm_value,
               NativeHandleKind expected_kind,
               uintptr_t* native_value = nullptr);

    // Invalidates every token referencing one exact native resource.
    size_t EraseNative(NativeHandleKind kind, uintptr_t native_value);

    // Invalidates child handles owned by one native resource, e.g. function
    // addresses exported by a dynamic library that is about to be unloaded.
    size_t EraseOwned(NativeHandleKind kind, uintptr_t owner_native_value);

    // Invalidates every live token of one kind without destroying its resource.
    // The caller remains responsible for closing/freeing the native resources.
    size_t InvalidateKind(NativeHandleKind kind);

    // Removes and returns all native resources of one kind. The caller owns
    // the returned resources and must close/free them after this call.
    std::vector<uintptr_t> TakeKind(NativeHandleKind kind);

    size_t ActiveCount() const;

private:
    struct Slot {
        uintptr_t native_value = 0;
        uintptr_t owner_native_value = 0;
        uint16_t generation = 1;
        NativeHandleKind kind = NativeHandleKind::kInvalid;
        bool retired = false;
    };

    static constexpr uint16_t kMaxGeneration = 0x0FFF;
    static constexpr size_t kMaxSlots = 0xFFFF;

    static bool IsValidKind(NativeHandleKind kind);
    static int32_t Encode(NativeHandleKind kind, uint16_t generation, uint16_t index);
    static bool Decode(int32_t scm_value,
                       NativeHandleKind& kind,
                       uint16_t& generation,
                       uint16_t& index);

    mutable std::mutex mutex_;
    std::vector<Slot> slots_;
    std::vector<uint16_t> free_slots_;
    size_t active_count_ = 0;
};

}  // namespace abi
}  // namespace cleo
