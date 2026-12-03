#pragma once

#include <cctype>
#include <string>

namespace cleomod {
namespace scm_vm {

// Strict weak ordering that reproduces CLEO-ANDROID's utils::string_compare:
// characters are compared case-insensitively one by one, and when one name is a
// case-insensitive prefix of the other the shorter name sorts first. Script start
// order (and invokable script ids) must match upstream, so std::less<> is not enough.
inline bool CompareScriptFileNames(
    const std::string& left, const std::string& right) noexcept {
    const std::size_t common = left.size() < right.size() ? left.size() : right.size();
    for (std::size_t index = 0U; index < common; ++index) {
        const int l = std::tolower(static_cast<unsigned char>(left[index]));
        const int r = std::tolower(static_cast<unsigned char>(right[index]));
        if (l < r) {
            return true;
        }
        if (l > r) {
            return false;
        }
    }
    return left.size() < right.size();
}

}  // namespace scm_vm
}  // namespace cleomod
