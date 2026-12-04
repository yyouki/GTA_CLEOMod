#pragma once

#include <cstddef>

namespace cleomod {
namespace arm64 {
namespace gtasa210 {

bool ExtractGnuBuildIdFromNotes(
    const unsigned char* notes, std::size_t notes_size,
    char* output, std::size_t output_capacity) noexcept;

bool IsBuildIdAllowed(
    const char* build_id, const char* semicolon_separated_allowlist) noexcept;

bool ReadLoadedLibraryBuildId(
    const char* soname, char* output, std::size_t output_capacity) noexcept;

bool IsSupportedLoadedGameBuild(
    char* detected_build_id, std::size_t output_capacity) noexcept;

}  // namespace gtasa210
}  // namespace arm64
}  // namespace cleomod
