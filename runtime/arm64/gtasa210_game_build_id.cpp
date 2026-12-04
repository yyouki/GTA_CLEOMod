#include "gtasa210_game_build_id.h"

#include <elf.h>
#include <link.h>

#include <cstdint>
#include <cstring>

#ifndef CLEOMOD_GTASA210_SUPPORTED_BUILD_IDS
#define CLEOMOD_GTASA210_SUPPORTED_BUILD_IDS ""
#endif

namespace cleomod {
namespace arm64 {
namespace gtasa210 {
namespace {

bool ReadU32Le(
    const unsigned char* data, std::size_t size, std::size_t offset,
    uint32_t* value) noexcept {
    if (data == nullptr || value == nullptr || offset > size ||
        size - offset < 4U) return false;
    *value = static_cast<uint32_t>(data[offset]) |
        (static_cast<uint32_t>(data[offset + 1U]) << 8U) |
        (static_cast<uint32_t>(data[offset + 2U]) << 16U) |
        (static_cast<uint32_t>(data[offset + 3U]) << 24U);
    return true;
}

bool Align4(std::size_t value, std::size_t* aligned) noexcept {
    if (aligned == nullptr || value > static_cast<std::size_t>(-1) - 3U) {
        return false;
    }
    *aligned = (value + 3U) & ~static_cast<std::size_t>(3U);
    return true;
}

int HexDigit(unsigned char value) noexcept {
    if (value < 10U) return '0' + value;
    return 'a' + (value - 10U);
}

struct LibrarySearch {
    const char* soname;
    char* output;
    std::size_t output_capacity;
    bool found = false;
};

int FindLibraryBuildId(
    dl_phdr_info* info, std::size_t, void* opaque) noexcept {
    auto* search = static_cast<LibrarySearch*>(opaque);
    if (search == nullptr || info == nullptr || info->dlpi_name == nullptr) {
        return 0;
    }
    const char* name = std::strrchr(info->dlpi_name, '/');
    name = name == nullptr ? info->dlpi_name : name + 1;
    if (std::strcmp(name, search->soname) != 0) return 0;

    for (ElfW(Half) index = 0U; index < info->dlpi_phnum; ++index) {
        const ElfW(Phdr)& header = info->dlpi_phdr[index];
        if (header.p_type != PT_NOTE || header.p_memsz == 0U) continue;
        const uintptr_t base = static_cast<uintptr_t>(info->dlpi_addr);
        if (header.p_vaddr > static_cast<ElfW(Addr)>(UINTPTR_MAX - base)) {
            continue;
        }
        const uintptr_t address = base + static_cast<uintptr_t>(header.p_vaddr);
        if (header.p_memsz > static_cast<ElfW(Xword)>(SIZE_MAX)) continue;
        if (ExtractGnuBuildIdFromNotes(
                reinterpret_cast<const unsigned char*>(address),
                static_cast<std::size_t>(header.p_memsz),
                search->output, search->output_capacity)) {
            search->found = true;
        }
        return 1;
    }
    return 1;
}

}  // namespace

bool ExtractGnuBuildIdFromNotes(
    const unsigned char* notes, std::size_t notes_size,
    char* output, std::size_t output_capacity) noexcept {
    if (notes == nullptr || output == nullptr || output_capacity == 0U) {
        return false;
    }
    output[0] = '\0';
    std::size_t offset = 0U;
    while (offset <= notes_size && notes_size - offset >= 12U) {
        uint32_t name_size = 0U;
        uint32_t desc_size = 0U;
        uint32_t type = 0U;
        if (!ReadU32Le(notes, notes_size, offset, &name_size) ||
            !ReadU32Le(notes, notes_size, offset + 4U, &desc_size) ||
            !ReadU32Le(notes, notes_size, offset + 8U, &type)) {
            return false;
        }
        std::size_t name_begin = offset + 12U;
        std::size_t name_end = 0U;
        std::size_t desc_begin = 0U;
        std::size_t desc_end = 0U;
        if (name_size > notes_size - name_begin ||
            !Align4(name_begin + name_size, &desc_begin) ||
            desc_begin > notes_size ||
            desc_size > notes_size - desc_begin ||
            !Align4(desc_begin + desc_size, &desc_end)) {
            return false;
        }
        name_end = name_begin + name_size;
        desc_end = desc_end > notes_size ? notes_size : desc_end;
        if (type == NT_GNU_BUILD_ID && name_size >= 4U &&
            std::memcmp(notes + name_begin, "GNU\0", 4U) == 0 &&
            desc_size > 0U) {
            if (static_cast<std::size_t>(desc_size) >
                (output_capacity - 1U) / 2U) {
                return false;
            }
            for (std::size_t i = 0U; i < desc_size; ++i) {
                const unsigned char byte = notes[desc_begin + i];
                output[2U * i] = static_cast<char>(HexDigit(byte >> 4U));
                output[2U * i + 1U] =
                    static_cast<char>(HexDigit(byte & 0x0FU));
            }
            output[2U * desc_size] = '\0';
            return true;
        }
        if (desc_end <= offset || desc_end == notes_size) break;
        offset = desc_end;
        (void)name_end;
    }
    return false;
}

bool IsBuildIdAllowed(
    const char* build_id, const char* allowlist) noexcept {
    if (build_id == nullptr || build_id[0] == '\0' ||
        allowlist == nullptr || allowlist[0] == '\0') {
        return false;
    }
    const std::size_t build_length = std::strlen(build_id);
    const char* cursor = allowlist;
    while (*cursor != '\0') {
        while (*cursor == ';' || *cursor == ' ' || *cursor == '\t' ||
               *cursor == '\n' || *cursor == '\r') ++cursor;
        const char* begin = cursor;
        while (*cursor != '\0' && *cursor != ';') ++cursor;
        const char* end = cursor;
        while (end > begin && (end[-1] == ' ' || end[-1] == '\t' ||
               end[-1] == '\n' || end[-1] == '\r')) --end;
        if (static_cast<std::size_t>(end - begin) == build_length) {
            bool equal = true;
            for (std::size_t i = 0U; i < build_length; ++i) {
                unsigned char left = static_cast<unsigned char>(begin[i]);
                unsigned char right = static_cast<unsigned char>(build_id[i]);
                if (left >= 'A' && left <= 'Z') left += 'a' - 'A';
                if (right >= 'A' && right <= 'Z') right += 'a' - 'A';
                if (left != right) { equal = false; break; }
            }
            if (equal) return true;
        }
        if (*cursor == ';') ++cursor;
    }
    return false;
}

bool ReadLoadedLibraryBuildId(
    const char* soname, char* output, std::size_t output_capacity) noexcept {
    if (soname == nullptr || soname[0] == '\0' || output == nullptr ||
        output_capacity == 0U) return false;
    output[0] = '\0';
    LibrarySearch search{soname, output, output_capacity, false};
    (void)dl_iterate_phdr(&FindLibraryBuildId, &search);
    return search.found;
}

bool IsSupportedLoadedGameBuild(
    char* detected_build_id, std::size_t output_capacity) noexcept {
    if (!ReadLoadedLibraryBuildId(
            "libGTASA.so", detected_build_id, output_capacity)) {
        return false;
    }
    return IsBuildIdAllowed(
        detected_build_id, CLEOMOD_GTASA210_SUPPORTED_BUILD_IDS);
}

}  // namespace gtasa210
}  // namespace arm64
}  // namespace cleomod
