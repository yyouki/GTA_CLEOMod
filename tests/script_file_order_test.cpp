#include "runtime/cleo_vm/script_file_order.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#define CHECK(condition)                                                  \
    do {                                                                  \
        if (!(condition)) {                                               \
            std::fprintf(stderr, "CHECK failed %s:%d: %s\n", __FILE__,    \
                         __LINE__, #condition);                           \
            std::abort();                                                 \
        }                                                                 \
    } while (false)

using cleomod::scm_vm::CompareScriptFileNames;

int main() {
    CHECK(CompareScriptFileNames("alpha.csa", "Zed.csa"));
    CHECK(!CompareScriptFileNames("Zed.csa", "alpha.csa"));
    CHECK(!CompareScriptFileNames("Same.csa", "same.CSA"));
    CHECK(!CompareScriptFileNames("same.CSA", "Same.csa"));
    CHECK(CompareScriptFileNames("a", "a.csa"));
    CHECK(!CompareScriptFileNames("a.csa", "a"));
    CHECK(CompareScriptFileNames("a.csa", "a.csi"));
    CHECK(!CompareScriptFileNames("", ""));
    CHECK(CompareScriptFileNames("", "a"));

    std::vector<std::string> names = {
        "Zed.csa", "beta.csi", "Alpha.csa", "alpha2.csa", "alpha.csa", "10.csa", "9.csa"};
    std::sort(names.begin(), names.end(), CompareScriptFileNames);
    const std::vector<std::string> expected = {
        "10.csa", "9.csa", "alpha.csa", "Alpha.csa", "alpha2.csa", "beta.csi", "Zed.csa"};
    CHECK(names.size() == expected.size());
    for (std::size_t index = 0; index < names.size(); ++index) {
        if (index == 2 || index == 3) {
            CHECK(names[index] == "alpha.csa" || names[index] == "Alpha.csa");
        } else {
            CHECK(names[index] == expected[index]);
        }
    }
    return 0;
}
