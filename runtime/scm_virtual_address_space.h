#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <mutex>

namespace cleomod {
namespace abi {

// Provides stable 32-bit SCM addresses for native 64-bit memory regions.
// The virtual range is reserved for explicit pointer-valued SCM data only.
class ScmVirtualAddressSpace final {
public:
    ScmVirtualAddressSpace() = default;
    ScmVirtualAddressSpace(const ScmVirtualAddressSpace&) = delete;
    ScmVirtualAddressSpace& operator=(const ScmVirtualAddressSpace&) = delete;

    // Maps [native_base, native_base + size) to a fresh 32-bit SCM range.
    // A released virtual range is never reused during this process lifetime.
    bool Map(uintptr_t native_base,
             size_t size,
             uint32_t& scm_base,
             uintptr_t owner_native_value = 0);

    // Resolves an address or an in-range offset to its native 64-bit address.
    bool Resolve(uint32_t scm_address,
                 uintptr_t& native_address,
                 size_t* bytes_remaining = nullptr) const;

    // Resolves a complete byte span without allowing it to cross the region.
    bool ResolveRange(uint32_t scm_address,
                      size_t size,
                      uintptr_t& native_address) const;

    // Encodes a native pointer only when it belongs to an active mapped region.
    bool Encode(uintptr_t native_address,
                uint32_t& scm_address,
                size_t* bytes_remaining = nullptr) const;

    // Releases one exact virtual base and optionally returns the native base.
    bool Unmap(uint32_t scm_base,
               uintptr_t* native_base = nullptr,
               size_t* size = nullptr);

    // Removes all virtual aliases associated with one native owner.
    size_t UnmapOwned(uintptr_t owner_native_value);

    // Invalidates all active mappings without resetting the monotonic address cursor.
    size_t Clear();

    size_t ActiveRegionCount() const;

    // Negative signed SCM values are reserved for virtual addresses. Positive
    // 31-bit values remain exclusively available to typed native-handle tokens.
    static constexpr uint32_t kAddressBase = 0x80000000U;
    static constexpr uint64_t kAddressLimit = 0x100000000ULL;

private:
    struct Region {
        uintptr_t native_base = 0;
        size_t size = 0;
        uintptr_t owner_native_value = 0;
    };

    static constexpr uint32_t kAddressAlignment = 16U;
    static constexpr uint32_t kGuardBytes = 16U;

    mutable std::mutex mutex_;
    std::map<uint32_t, Region> regions_;
    uint64_t next_address_ = kAddressBase;
};

// Process-wide address map for pointer-valued SCM data.
ScmVirtualAddressSpace& VirtualAddresses();

}  // namespace abi
}  // namespace cleomod
