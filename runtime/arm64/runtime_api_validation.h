#pragma once

#include "cleo_arm64_runtime_api.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum cleo_arm64_runtime_validation_status_v1 {
    CLEO_ARM64_VALIDATION_OK = 0,
    CLEO_ARM64_VALIDATION_NULL_ARGUMENT = 1,
    CLEO_ARM64_VALIDATION_ABI_VERSION = 2,
    CLEO_ARM64_VALIDATION_STRUCT_SIZE = 3,
    CLEO_ARM64_VALIDATION_MISSING_CALLBACK = 4,
    CLEO_ARM64_VALIDATION_MISSING_CAPABILITY = 5,
    CLEO_ARM64_VALIDATION_GAME_IDENTITY = 6,
    CLEO_ARM64_VALIDATION_VM_WORD_SIZE = 7,
    CLEO_ARM64_VALIDATION_NATIVE_POINTER_SIZE = 8,
    CLEO_ARM64_VALIDATION_SCRIPT_LAYOUT = 9,
    CLEO_ARM64_VALIDATION_BUILD_ID = 10
} cleo_arm64_runtime_validation_status_v1;

/* Validate the callbacks provided by the CLEOMod wrapper. */
uint32_t cleo_arm64_validate_host_api_v1(
    const cleo_arm64_host_api_v1* host_api);

/* Validate the target game/package descriptor supplied by the core. */
uint32_t cleo_arm64_validate_game_descriptor_v1(
    const cleo_arm64_game_descriptor_v1* descriptor);

/* Validate the complete core API, host API and target game descriptor. */
uint32_t cleo_arm64_validate_runtime_v1(
    const cleo_arm64_runtime_api_v1* runtime_api,
    const cleo_arm64_host_api_v1* host_api,
    const cleo_arm64_game_descriptor_v1* game_descriptor);

#ifdef __cplusplus
} /* extern "C" */
#endif
