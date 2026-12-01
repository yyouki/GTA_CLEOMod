#include "runtime_api_bootstrap.h"

#include <cstring>

namespace {

constexpr uint64_t kRequiredRuntimeCapabilities =
    CLEO_ARM64_CAP_TYPED_NATIVE_HANDLES |
    CLEO_ARM64_CAP_SCM_VIRTUAL_ADDRESSES |
    CLEO_ARM64_CAP_SCRIPT_LIFECYCLE_EVENTS |
    CLEO_ARM64_CAP_AAPCS64_INTEGER_CALLS |
    CLEO_ARM64_CAP_AAPCS64_FLOAT_CALLS |
    CLEO_ARM64_CAP_GAME_LAYOUT_DESCRIPTOR |
    CLEO_ARM64_CAP_RUNTIME_SELF_TEST;

bool SameText(const char* left, const char* right) {
    return left != nullptr && right != nullptr &&
           std::strcmp(left, right) == 0;
}

bool SameGameDescriptor(
    const cleo_arm64_game_descriptor_v1& actual,
    const cleo_arm64_game_descriptor_v1& expected) {
    return actual.game_identifier == expected.game_identifier &&
           actual.package_version_code == expected.package_version_code &&
           actual.script_vm_word_size == expected.script_vm_word_size &&
           actual.native_pointer_size == expected.native_pointer_size &&
           actual.script_handle_size == expected.script_handle_size &&
           actual.script_handle_alignment == expected.script_handle_alignment &&
           actual.script_pool_entry_stride == expected.script_pool_entry_stride &&
           actual.main_library_build_id_hash ==
               expected.main_library_build_id_hash &&
           SameText(actual.package_name, expected.package_name) &&
           SameText(actual.package_version, expected.package_version) &&
           SameText(actual.main_library_name, expected.main_library_name) &&
           SameText(actual.layout_identifier, expected.layout_identifier);
}

void RollbackRuntime(
    const cleo_arm64_runtime_api_v1* runtime_api,
    void* runtime_instance) {
    if (runtime_instance != nullptr) {
        runtime_api->shutdown(runtime_instance);
    }
}

}  // namespace

extern "C" uint32_t cleo_arm64_bootstrap_runtime_v1(
    const cleo_arm64_runtime_api_v1* runtime_api,
    const cleo_arm64_host_api_v1* host_api,
    const cleo_arm64_game_descriptor_v1* expected_game,
    cleo_arm64_script_lifecycle_callback_v1 lifecycle_callback,
    void* callback_context,
    void** runtime_instance) {
    if (runtime_instance == nullptr || runtime_api == nullptr ||
        host_api == nullptr || expected_game == nullptr ||
        lifecycle_callback == nullptr) {
        return CLEO_ARM64_BOOTSTRAP_INVALID_ARGUMENT;
    }
    *runtime_instance = nullptr;

    /* Check the fixed header before calling any producer-supplied function. */
    if (runtime_api->struct_size < sizeof(cleo_arm64_runtime_api_v1) ||
        runtime_api->abi_version != CLEO_ARM64_RUNTIME_ABI_V1 ||
        runtime_api->get_game_descriptor == nullptr ||
        runtime_api->initialize == nullptr ||
        runtime_api->shutdown == nullptr ||
        runtime_api->register_opcodes == nullptr ||
        runtime_api->subscribe_script_lifecycle == nullptr ||
        runtime_api->run_abi_self_test == nullptr ||
        (runtime_api->capability_flags & kRequiredRuntimeCapabilities) !=
            kRequiredRuntimeCapabilities) {
        return CLEO_ARM64_BOOTSTRAP_INVALID_RUNTIME_API;
    }

    if (cleo_arm64_validate_host_api_v1(host_api) !=
        CLEO_ARM64_VALIDATION_OK) {
        return CLEO_ARM64_BOOTSTRAP_INVALID_HOST_API;
    }
    if (cleo_arm64_validate_game_descriptor_v1(expected_game) !=
        CLEO_ARM64_VALIDATION_OK) {
        return CLEO_ARM64_BOOTSTRAP_INVALID_EXPECTED_GAME;
    }

    cleo_arm64_game_descriptor_v1 actual_game = {};
    actual_game.struct_size = sizeof(actual_game);
    if (runtime_api->get_game_descriptor(&actual_game) != 0) {
        return CLEO_ARM64_BOOTSTRAP_GAME_DESCRIPTOR_QUERY_FAILED;
    }
    if (cleo_arm64_validate_game_descriptor_v1(&actual_game) !=
        CLEO_ARM64_VALIDATION_OK) {
        return CLEO_ARM64_BOOTSTRAP_INVALID_GAME_DESCRIPTOR;
    }
    if (!SameGameDescriptor(actual_game, *expected_game)) {
        return CLEO_ARM64_BOOTSTRAP_GAME_DESCRIPTOR_MISMATCH;
    }

    if (cleo_arm64_validate_runtime_v1(
            runtime_api, host_api, &actual_game) !=
        CLEO_ARM64_VALIDATION_OK) {
        return CLEO_ARM64_BOOTSTRAP_INVALID_RUNTIME_API;
    }

    void* instance = nullptr;
    const int32_t initialize_status =
        runtime_api->initialize(host_api, &instance);
    if (initialize_status != 0 || instance == nullptr) {
        RollbackRuntime(runtime_api, instance);
        return CLEO_ARM64_BOOTSTRAP_INITIALIZE_FAILED;
    }

    uint32_t self_test_mask = 0;
    if (runtime_api->run_abi_self_test(instance, &self_test_mask) != 0 ||
        (self_test_mask & CLEO_ARM64_RUNTIME_SELF_TEST_REQUIRED_MASK) !=
            CLEO_ARM64_RUNTIME_SELF_TEST_REQUIRED_MASK) {
        RollbackRuntime(runtime_api, instance);
        return CLEO_ARM64_BOOTSTRAP_SELF_TEST_FAILED;
    }

    if (runtime_api->subscribe_script_lifecycle(
            instance, lifecycle_callback, callback_context) != 0) {
        RollbackRuntime(runtime_api, instance);
        return CLEO_ARM64_BOOTSTRAP_LIFECYCLE_SUBSCRIPTION_FAILED;
    }

    if (runtime_api->register_opcodes(instance) != 0) {
        RollbackRuntime(runtime_api, instance);
        return CLEO_ARM64_BOOTSTRAP_OPCODE_REGISTRATION_FAILED;
    }

    *runtime_instance = instance;
    return CLEO_ARM64_BOOTSTRAP_OK;
}
