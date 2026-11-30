#include "../runtime/scm_virtual_address_space.h"

#include <cassert>
#include <cstdint>

using cleomod::abi::ScmVirtualAddressSpace;

int main() {
    ScmVirtualAddressSpace address_space;

    uint8_t first_region[128] = {};
    uint8_t second_region[64] = {};
    uint32_t first_base = 0;
    uint32_t second_base = 0;
    uintptr_t native = 0;
    size_t remaining = 0;

    assert(address_space.Map(reinterpret_cast<uintptr_t>(first_region),
                             sizeof(first_region), first_base));
    assert(first_base >= ScmVirtualAddressSpace::kAddressBase);
    assert(address_space.Resolve(first_base, native, &remaining));
    assert(native == reinterpret_cast<uintptr_t>(first_region));
    assert(remaining == sizeof(first_region));

    // Pointer arithmetic in SCM maps to the same byte offset natively.
    assert(address_space.Resolve(first_base + 23U, native, &remaining));
    assert(native == reinterpret_cast<uintptr_t>(first_region + 23));
    assert(remaining == sizeof(first_region) - 23U);

    assert(address_space.ResolveRange(first_base + 16U, 32U, native));
    assert(native == reinterpret_cast<uintptr_t>(first_region + 16));
    assert(!address_space.ResolveRange(first_base + 100U, 32U, native));
    assert(!address_space.Resolve(first_base + sizeof(first_region), native));

    assert(address_space.Map(reinterpret_cast<uintptr_t>(second_region),
                             sizeof(second_region), second_base));
    assert(second_base > first_base + sizeof(first_region));
    assert(address_space.Resolve(second_base + 8U, native));
    assert(native == reinterpret_cast<uintptr_t>(second_region + 8));
    assert(address_space.ActiveRegionCount() == 2);

    uintptr_t unmapped_native = 0;
    size_t unmapped_size = 0;
    assert(address_space.Unmap(first_base, &unmapped_native, &unmapped_size));
    assert(unmapped_native == reinterpret_cast<uintptr_t>(first_region));
    assert(unmapped_size == sizeof(first_region));
    assert(!address_space.Resolve(first_base, native));
    assert(address_space.ActiveRegionCount() == 1);

    // Freed virtual addresses are not recycled, preventing stale aliases.
    uint8_t third_region[32] = {};
    uint32_t third_base = 0;
    assert(address_space.Map(reinterpret_cast<uintptr_t>(third_region),
                             sizeof(third_region), third_base));
    assert(third_base > second_base + sizeof(second_region));
    assert(!address_space.Resolve(first_base + 4U, native));

    // Invalid maps and non-base unmaps are rejected.
    uint32_t invalid_base = 99;
    assert(!address_space.Map(0, 10, invalid_base));
    assert(invalid_base == 0);
    assert(!address_space.Map(reinterpret_cast<uintptr_t>(third_region), 0,
                              invalid_base));
    assert(!address_space.Unmap(second_base + 1U));
    assert(address_space.Unmap(second_base));
    assert(address_space.Unmap(third_base));
    assert(address_space.ActiveRegionCount() == 0);
    return 0;
}
