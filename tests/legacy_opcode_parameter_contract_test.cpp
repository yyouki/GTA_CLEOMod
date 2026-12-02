#include "runtime/arm64/legacy_opcode_parameter_contract.h"

#include <cassert>
#include <cstdint>
#include <vector>

namespace {

struct FakeScriptVariable {
    uint32_t value = 0U;
};

void TestOffsetIsReadBeforeDestination() {
    FakeScriptVariable variable;
    std::vector<int> call_order;
    const uint32_t expected_offset = 0xFFFFFFFEU;

    auto read_parameter = [&](uint32_t* value) {
        call_order.push_back(1);  // The label offset must be consumed first.
        *value = expected_offset;
        return true;
    };
    auto get_destination = [&]() -> FakeScriptVariable* {
        call_order.push_back(2);  // Destination lookup advances the SCM cursor.
        return &variable;
    };

    uint32_t offset = 0U;
    FakeScriptVariable* destination = nullptr;
    const bool success =
        cleomod::arm64::gtasa210::ReadGetLabelPointerOperands(
            read_parameter, get_destination, &offset, &destination);

    assert(success);
    assert(offset == expected_offset);
    assert(destination == &variable);
    assert((call_order == std::vector<int>{1, 2}));
}

void TestFailedOffsetReadDoesNotConsumeDestination() {
    std::vector<int> call_order;
    auto read_parameter = [&](uint32_t* value) {
        call_order.push_back(1);
        *value = 7U;
        return false;
    };
    auto get_destination = [&]() -> FakeScriptVariable* {
        call_order.push_back(2);
        return nullptr;
    };

    uint32_t offset = 99U;
    FakeScriptVariable* destination =
        reinterpret_cast<FakeScriptVariable*>(static_cast<uintptr_t>(1U));
    const bool success =
        cleomod::arm64::gtasa210::ReadGetLabelPointerOperands(
            read_parameter, get_destination, &offset, &destination);

    assert(!success);
    assert(offset == 0U);
    assert(destination == nullptr);
    assert((call_order == std::vector<int>{1}));
}

void TestFailedDestinationLookupDoesNotPublishOffset() {
    std::vector<int> call_order;
    auto read_parameter = [&](uint32_t* value) {
        call_order.push_back(1);
        *value = 0x12345678U;
        return true;
    };
    auto get_destination = [&]() -> FakeScriptVariable* {
        call_order.push_back(2);
        return nullptr;
    };

    uint32_t offset = 99U;
    FakeScriptVariable* destination =
        reinterpret_cast<FakeScriptVariable*>(static_cast<uintptr_t>(1U));
    const bool success =
        cleomod::arm64::gtasa210::ReadGetLabelPointerOperands(
            read_parameter, get_destination, &offset, &destination);

    assert(!success);
    assert(offset == 0U);
    assert(destination == nullptr);
    assert((call_order == std::vector<int>{1, 2}));
}

void TestNullOutputsDoNotConsumeBytecode() {
    int calls = 0;
    auto read_parameter = [&](uint32_t*) {
        ++calls;
        return true;
    };
    auto get_destination = [&]() -> FakeScriptVariable* {
        ++calls;
        return nullptr;
    };

    assert(!cleomod::arm64::gtasa210::ReadGetLabelPointerOperands(
        read_parameter, get_destination,
        static_cast<uint32_t*>(nullptr),
        static_cast<FakeScriptVariable**>(nullptr)));
    assert(calls == 0);
}

}  // namespace

int main() {
    TestOffsetIsReadBeforeDestination();
    TestFailedOffsetReadDoesNotConsumeDestination();
    TestFailedDestinationLookupDoesNotPublishOffset();
    TestNullOutputsDoNotConsumeBytecode();
    return 0;
}
