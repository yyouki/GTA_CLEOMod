#include "gtasa210_external_script_regions.h"

#include <array>
#include <mutex>

namespace cleomod {
namespace arm64 {
namespace gtasa210 {
namespace {

struct RegionEntry {
    const uint8_t* begin = nullptr;
    std::size_t size = 0U;
    uint64_t owner = 0U;
};

std::mutex g_region_mutex;
std::array<RegionEntry, kMaxExternalScriptBytecodeRegions> g_regions = {};

bool GetRangeEnd(
    const uint8_t* begin, std::size_t size, uintptr_t* end) noexcept {
    if (begin == nullptr || size == 0U || end == nullptr) return false;
    const uintptr_t start = reinterpret_cast<uintptr_t>(begin);
    if (size > UINTPTR_MAX - start) return false;
    *end = start + size;
    return true;
}

bool Overlaps(
    const uint8_t* first_begin, std::size_t first_size,
    const uint8_t* second_begin, std::size_t second_size) noexcept {
    uintptr_t first_end = 0U;
    uintptr_t second_end = 0U;
    if (!GetRangeEnd(first_begin, first_size, &first_end) ||
        !GetRangeEnd(second_begin, second_size, &second_end)) {
        return true;
    }
    const uintptr_t first_start =
        reinterpret_cast<uintptr_t>(first_begin);
    const uintptr_t second_start =
        reinterpret_cast<uintptr_t>(second_begin);
    return first_start < second_end && second_start < first_end;
}

}  // namespace

bool RegisterExternalScriptBytecodeRegion(
    const uint8_t* begin, std::size_t size, uint64_t owner) noexcept {
    uintptr_t range_end = 0U;
    if (owner == 0U || size > kMaxExternalScriptBytecodeRegionBytes ||
        !GetRangeEnd(begin, size, &range_end)) {
        return false;
    }
    (void)range_end;

    std::lock_guard<std::mutex> lock(g_region_mutex);
    RegionEntry* free_entry = nullptr;
    for (RegionEntry& entry : g_regions) {
        if (entry.begin == nullptr) {
            if (free_entry == nullptr) free_entry = &entry;
            continue;
        }

        if (entry.begin == begin && entry.size == size &&
            entry.owner == owner) {
            return true;  // Idempotent registration.
        }
        if (Overlaps(begin, size, entry.begin, entry.size)) {
            return false;
        }
    }

    if (free_entry == nullptr) return false;
    free_entry->begin = begin;
    free_entry->size = size;
    free_entry->owner = owner;
    return true;
}

std::size_t UnregisterExternalScriptBytecodeRegions(
    uint64_t owner) noexcept {
    if (owner == 0U) return 0U;

    std::lock_guard<std::mutex> lock(g_region_mutex);
    std::size_t removed = 0U;
    for (RegionEntry& entry : g_regions) {
        if (entry.begin != nullptr && entry.owner == owner) {
            entry = {};
            ++removed;
        }
    }
    return removed;
}

std::size_t CopyExternalScriptBytecodeRegions(
    scm_vm::ScmBytecodeRegion* output, std::size_t capacity) noexcept {
    if (output == nullptr || capacity == 0U) return 0U;

    std::lock_guard<std::mutex> lock(g_region_mutex);
    std::size_t copied = 0U;
    for (const RegionEntry& entry : g_regions) {
        if (entry.begin == nullptr) continue;
        if (copied >= capacity) break;
        output[copied++] = {entry.begin, entry.size};
    }
    return copied;
}

}  // namespace gtasa210
}  // namespace arm64
}  // namespace cleomod

extern "C" bool cleomod_arm64_register_external_script_region(
    const void* begin, std::size_t size, uint64_t owner) noexcept {
    return cleomod::arm64::gtasa210::RegisterExternalScriptBytecodeRegion(
        static_cast<const uint8_t*>(begin), size, owner);
}

extern "C" std::size_t cleomod_arm64_unregister_external_script_regions(
    uint64_t owner) noexcept {
    return cleomod::arm64::gtasa210::UnregisterExternalScriptBytecodeRegions(
        owner);
}
