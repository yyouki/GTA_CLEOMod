#include "../runtime/scm_virtual_address_space.h"
#include "../runtime/scm_native_handle_registry.h"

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
    assert(first_base >= 0x80000000U);
    assert(static_cast<int32_t>(first_base) < 0);
    assert(address_space.Resolve(first_base, native, &remaining));
    assert(native == reinterpret_cast<uintptr_t>(first_region));
    assert(remaining == sizeof(first_region));

    // Pointer arithmetic in SCM maps to the same byte offset natively.
    assert(address_space.Resolve(first_base + 23U, native, &remaining));
    assert(native == reinterpret_cast<uintptr_t>(first_region + 23));
    assert(remaining == sizeof(first_region) - 23U);
    uint32_t encoded_pointer = 0;
    assert(address_space.Encode(
        reinterpret_cast<uintptr_t>(first_region + 23), encoded_pointer,
        &remaining));
    assert(encoded_pointer == first_base + 23U);
    assert(remaining == sizeof(first_region) - 23U);
    assert(!address_space.Encode(
        reinterpret_cast<uintptr_t>(first_region + sizeof(first_region)),
        encoded_pointer));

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
    assert(!address_space.Encode(
        reinterpret_cast<uintptr_t>(first_region), encoded_pointer));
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

    // Sign-extended negative SCM addresses must decode back to the same word.
    uint32_t decoded_address = 0;
    const uint32_t negative_scm_word = 0x80001234U;
    const uintptr_t sign_extended_word = static_cast<uintptr_t>(
        static_cast<intptr_t>(static_cast<int32_t>(negative_scm_word)));
    assert(cleomod::abi::DecodeScmVirtualAddressPointer(
        sign_extended_word, decoded_address));
    assert(decoded_address == negative_scm_word);

#if UINTPTR_MAX > UINT32_MAX
    // A native AArch64 pointer must not be mistaken for a 32-bit SCM address.
    const uintptr_t native_only_value =
        static_cast<uintptr_t>(0x0000007F12345678ULL);
    assert(!cleomod::abi::DecodeScmVirtualAddressPointer(
        native_only_value, decoded_address));
#endif

    // Exercise the shared registry helpers with the AArch64 code path enabled.
    uint8_t shared_region[48] = {};
    uint32_t shared_base = 0;
    assert(cleomod::abi::MapScmVirtualAddress(
        reinterpret_cast<uintptr_t>(shared_region),
        sizeof(shared_region), shared_base));
    assert(cleomod::abi::ResolveScmVirtualAddress(
        shared_base + 12U, native, &remaining));
    assert(native == reinterpret_cast<uintptr_t>(shared_region + 12));
    assert(remaining == sizeof(shared_region) - 12U);
    assert(cleomod::abi::ResolveScmVirtualAddressRange(
        shared_base + 8U, 24U, native));
    assert(native == reinterpret_cast<uintptr_t>(shared_region + 8));

    uintptr_t unmapped_shared = 0;
    size_t unmapped_shared_size = 0;
    assert(cleomod::abi::UnmapScmVirtualAddress(
        shared_base, unmapped_shared, &unmapped_shared_size));
    assert(unmapped_shared == reinterpret_cast<uintptr_t>(shared_region));
    assert(unmapped_shared_size == sizeof(shared_region));
    assert(!cleomod::abi::ResolveScmVirtualAddress(shared_base, native));

    // A call-scoped pointer alias is created only when no existing mapping
    // covers the native object, then invalidated with its owner.
    int call_local_value = 42;
    int call_owner = 0;
    uint32_t call_local_alias = 0;
    assert(cleomod::abi::MapOrEncodeScmVirtualAddress(
        reinterpret_cast<uintptr_t>(&call_local_value),
        sizeof(call_local_value),
        call_local_alias,
        reinterpret_cast<uintptr_t>(&call_owner)));
    assert(cleomod::abi::ResolveScmVirtualAddress(
        call_local_alias, native, &remaining));
    assert(native == reinterpret_cast<uintptr_t>(&call_local_value));
    assert(remaining >= sizeof(call_local_value));
    assert(cleomod::abi::UnmapOwnedScmVirtualAddresses(
        reinterpret_cast<uintptr_t>(&call_owner)) == 1);
    assert(!cleomod::abi::ResolveScmVirtualAddress(call_local_alias, native));

    // Owner-scoped mappings are removed when their script owner is destroyed.
    uint8_t script_var_a[4] = {};
    uint8_t script_var_b[4] = {};
    int script_owner_a = 0;
    int script_owner_b = 0;
    uint32_t script_var_address_a = 0;
    uint32_t script_var_address_b = 0;
    assert(address_space.Map(
        reinterpret_cast<uintptr_t>(script_var_a), sizeof(script_var_a),
        script_var_address_a, reinterpret_cast<uintptr_t>(&script_owner_a)));
    assert(address_space.Map(
        reinterpret_cast<uintptr_t>(script_var_b), sizeof(script_var_b),
        script_var_address_b, reinterpret_cast<uintptr_t>(&script_owner_b)));
    assert(address_space.UnmapOwned(
        reinterpret_cast<uintptr_t>(&script_owner_a)) == 1);
    assert(!address_space.Resolve(script_var_address_a, native));
    assert(address_space.Resolve(script_var_address_b, native));
    assert(native == reinterpret_cast<uintptr_t>(script_var_b));
    assert(address_space.Clear() == 1);
    assert(!address_space.Resolve(script_var_address_b, native));
    assert(address_space.ActiveRegionCount() == 0);
    return 0;
}
