#include "scm_virtual_address_space.h"

#include <limits>

namespace cleomod {
namespace abi {

bool ScmVirtualAddressSpace::Map(uintptr_t native_base,
                                 size_t size,
                                 uint32_t& scm_base,
                                 uintptr_t owner_native_value) {
    scm_base = 0;
    if (native_base == 0 || size == 0) {
        return false;
    }

    // Reject native ranges whose end would wrap uintptr_t.
    if (size > std::numeric_limits<uintptr_t>::max() - native_base) {
        return false;
    }

    std::lock_guard<std::mutex> lock(mutex_);

    const uint64_t alignment_mask = kAddressAlignment - 1U;
    const uint64_t base =
        (next_address_ + alignment_mask) & ~alignment_mask;
    if (base < kAddressBase ||
        base >= kAddressLimit ||
        size > kAddressLimit - base - kGuardBytes ||
        base > std::numeric_limits<uint32_t>::max()) {
        return false;
    }

    const uint64_t end = base + static_cast<uint64_t>(size);
    const uint64_t next = end + kGuardBytes;

    const uint32_t virtual_base = static_cast<uint32_t>(base);
    const auto inserted = regions_.emplace(
        virtual_base, Region{native_base, size, owner_native_value});
    if (!inserted.second) {
        return false;
    }

    // Never recycle virtual addresses. A stale SCM value therefore cannot
    // resolve to a different native allocation after an unmap.
    next_address_ = next;
    scm_base = virtual_base;
    return true;
}

bool ScmVirtualAddressSpace::Encode(uintptr_t native_address,
                                     uint32_t& scm_address,
                                     size_t* bytes_remaining) const {
    scm_address = 0;
    if (native_address == 0) {
        return false;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& entry : regions_) {
        const Region& region = entry.second;
        if (native_address < region.native_base) {
            continue;
        }

        const uintptr_t offset = native_address - region.native_base;
        if (offset >= region.size) {
            continue;
        }

        scm_address = entry.first + static_cast<uint32_t>(offset);
        if (bytes_remaining != nullptr) {
            *bytes_remaining = region.size - static_cast<size_t>(offset);
        }
        return true;
    }

    return false;
}

bool ScmVirtualAddressSpace::Resolve(uint32_t scm_address,
                                     uintptr_t& native_address,
                                     size_t* bytes_remaining) const {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = regions_.upper_bound(scm_address);
    if (it == regions_.begin()) {
        return false;
    }
    --it;

    const uint64_t offset =
        static_cast<uint64_t>(scm_address) - it->first;
    if (offset >= it->second.size ||
        offset > std::numeric_limits<uintptr_t>::max() -
                     it->second.native_base) {
        return false;
    }

    native_address = it->second.native_base + static_cast<uintptr_t>(offset);
    if (bytes_remaining != nullptr) {
        *bytes_remaining = it->second.size - static_cast<size_t>(offset);
    }
    return true;
}

bool ScmVirtualAddressSpace::ResolveRange(uint32_t scm_address,
                                          size_t size,
                                          uintptr_t& native_address) const {
    uintptr_t resolved = 0;
    size_t remaining = 0;
    if (!Resolve(scm_address, resolved, &remaining) || size > remaining) {
        return false;
    }

    native_address = resolved;
    return true;
}

bool ScmVirtualAddressSpace::Unmap(uint32_t scm_base,
                                   uintptr_t* native_base,
                                   size_t* size) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = regions_.find(scm_base);
    if (it == regions_.end()) {
        return false;
    }

    if (native_base != nullptr) {
        *native_base = it->second.native_base;
    }
    if (size != nullptr) {
        *size = it->second.size;
    }

    regions_.erase(it);
    return true;
}

size_t ScmVirtualAddressSpace::UnmapOwned(uintptr_t owner_native_value) {
    if (owner_native_value == 0) {
        return 0;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    size_t removed = 0;
    for (auto it = regions_.begin(); it != regions_.end();) {
        if (it->second.owner_native_value == owner_native_value) {
            it = regions_.erase(it);
            ++removed;
        } else {
            ++it;
        }
    }
    return removed;
}

size_t ScmVirtualAddressSpace::Clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    const size_t removed = regions_.size();
    regions_.clear();
    return removed;
}

size_t ScmVirtualAddressSpace::ActiveRegionCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return regions_.size();
}

ScmVirtualAddressSpace& VirtualAddresses() {
    static ScmVirtualAddressSpace address_space;
    return address_space;
}

}  // namespace abi
}  // namespace cleomod
