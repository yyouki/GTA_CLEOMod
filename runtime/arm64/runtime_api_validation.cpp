#include "runtime_api_validation.h"

#include <string.h>

namespace {

constexpr uint64_t kRequiredCapabilities =
    CLEO_ARM64_CAP_TYPED_NATIVE_HANDLES |
    CLEO_ARM64_CAP_SCM_VIRTUAL_ADDRESSES |
    CLEO_ARM64_CAP_SCRIPT_LIFECYCLE_EVENTS |
    CLEO_ARM64_CAP_AAPCS64_INTEGER_CALLS |
    CLEO_ARM64_CAP_AAPCS64_FLOAT_CALLS |
    CLEO_ARM64_CAP_GAME_LAYOUT_DESCRIPTOR |
    CLEO_ARM64_CAP_RUNTIME_SELF_TEST;

bool IsPowerOfTwo(uint32_t value) {
    return value != 0U && (value & (value - 1U)) == 0U;
}

bool IsNonEmpty(const char* value) {
    return value != nullptr && value[0] != '\0';
}

}  // namespace

extern "C" uint32_t cleo_arm64_validate_host_api_v1(
    const cleo_arm64_host_api_v1* host_api) {
    if (host_api == nullptr) {
        return CLEO_ARM64_VALIDATION_NULL_ARGUMENT;
    }
    if (host_api->struct_size < sizeof(cleo_arm64_host_api_v1)) {
        return CLEO_ARM64_VALIDATION_STRUCT_SIZE;
    }
    if (host_api->abi_version != CLEO_ARM64_RUNTIME_ABI_V1) {
        return CLEO_ARM64_VALIDATION_ABI_VERSION;
    }

    if (host_api->get_main_library_symbol == nullptr ||
        host_api->register_opcode == nullptr ||
        host_api->register_opcode_function == nullptr ||
        host_api->read_param == nullptr ||
        host_api->get_script_variable == nullptr ||
        host_api->resolve_scm_address == nullptr ||
        host_api->encode_native_address == nullptr ||
        host_api->resolve_native_handle == nullptr ||
        host_api->release_native_handle == nullptr ||
        host_api->call_native == nullptr) {
        return CLEO_ARM64_VALIDATION_MISSING_CALLBACK;
    }

    return CLEO_ARM64_VALIDATION_OK;
}

extern "C" uint32_t cleo_arm64_validate_game_descriptor_v1(
    const cleo_arm64_game_descriptor_v1* descriptor) {
    if (descriptor == nullptr) {
        return CLEO_ARM64_VALIDATION_NULL_ARGUMENT;
    }
    if (descriptor->struct_size < sizeof(cleo_arm64_game_descriptor_v1)) {
        return CLEO_ARM64_VALIDATION_STRUCT_SIZE;
    }
    if (descriptor->game_identifier > 4U ||
        !IsNonEmpty(descriptor->package_name) ||
        !IsNonEmpty(descriptor->package_version) ||
        !IsNonEmpty(descriptor->main_library_name) ||
        !IsNonEmpty(descriptor->layout_identifier)) {
        return CLEO_ARM64_VALIDATION_GAME_IDENTITY;
    }
    if (descriptor->script_vm_word_size != sizeof(uint32_t)) {
        return CLEO_ARM64_VALIDATION_VM_WORD_SIZE;
    }
    if (descriptor->native_pointer_size != sizeof(uintptr_t) ||
        descriptor->native_pointer_size != 8U) {
        return CLEO_ARM64_VALIDATION_NATIVE_POINTER_SIZE;
    }
    if (descriptor->script_handle_size == 0U ||
        !IsPowerOfTwo(descriptor->script_handle_alignment) ||
        descriptor->script_handle_size % descriptor->script_handle_alignment != 0U ||
        descriptor->script_pool_entry_stride == 0U) {
        return CLEO_ARM64_VALIDATION_SCRIPT_LAYOUT;
    }
    if (descriptor->main_library_build_id_hash == 0U) {
        return CLEO_ARM64_VALIDATION_BUILD_ID;
    }

    return CLEO_ARM64_VALIDATION_OK;
}

extern "C" uint32_t cleo_arm64_validate_runtime_v1(
    const cleo_arm64_runtime_api_v1* runtime_api,
    const cleo_arm64_host_api_v1* host_api,
    const cleo_arm64_game_descriptor_v1* game_descriptor) {
    if (runtime_api == nullptr || host_api == nullptr ||
        game_descriptor == nullptr) {
        return CLEO_ARM64_VALIDATION_NULL_ARGUMENT;
    }
    if (runtime_api->struct_size < sizeof(cleo_arm64_runtime_api_v1)) {
        return CLEO_ARM64_VALIDATION_STRUCT_SIZE;
    }
    if (runtime_api->abi_version != CLEO_ARM64_RUNTIME_ABI_V1) {
        return CLEO_ARM64_VALIDATION_ABI_VERSION;
    }
    if ((runtime_api->capability_flags & kRequiredCapabilities) !=
        kRequiredCapabilities) {
        return CLEO_ARM64_VALIDATION_MISSING_CAPABILITY;
    }
    if (runtime_api->get_game_descriptor == nullptr ||
        runtime_api->initialize == nullptr ||
        runtime_api->shutdown == nullptr ||
        runtime_api->register_opcodes == nullptr ||
        runtime_api->subscribe_script_lifecycle == nullptr ||
        runtime_api->run_abi_self_test == nullptr) {
        return CLEO_ARM64_VALIDATION_MISSING_CALLBACK;
    }

    const uint32_t host_status = cleo_arm64_validate_host_api_v1(host_api);
    if (host_status != CLEO_ARM64_VALIDATION_OK) {
        return host_status;
    }

    return cleo_arm64_validate_game_descriptor_v1(game_descriptor);
}
