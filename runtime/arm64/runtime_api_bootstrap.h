#pragma once

#include "runtime_api_validation.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum cleo_arm64_runtime_bootstrap_status_v1 {
    CLEO_ARM64_BOOTSTRAP_OK = 0,
    CLEO_ARM64_BOOTSTRAP_INVALID_ARGUMENT = 1,
    CLEO_ARM64_BOOTSTRAP_INVALID_RUNTIME_API = 2,
    CLEO_ARM64_BOOTSTRAP_INVALID_HOST_API = 3,
    CLEO_ARM64_BOOTSTRAP_INVALID_EXPECTED_GAME = 4,
    CLEO_ARM64_BOOTSTRAP_GAME_DESCRIPTOR_QUERY_FAILED = 5,
    CLEO_ARM64_BOOTSTRAP_INVALID_GAME_DESCRIPTOR = 6,
    CLEO_ARM64_BOOTSTRAP_GAME_DESCRIPTOR_MISMATCH = 7,
    CLEO_ARM64_BOOTSTRAP_INITIALIZE_FAILED = 8,
    CLEO_ARM64_BOOTSTRAP_SELF_TEST_FAILED = 9,
    CLEO_ARM64_BOOTSTRAP_LIFECYCLE_SUBSCRIPTION_FAILED = 10,
    CLEO_ARM64_BOOTSTRAP_OPCODE_REGISTRATION_FAILED = 11
} cleo_arm64_runtime_bootstrap_status_v1;

/*
 * Query and validate the runtime's game descriptor against independently
 * detected host metadata before initializing the runtime. On any failure
 * after initialization, shutdown() is called and *runtime_instance is null.
 *
 * lifecycle_callback is required because script-reference cleanup is part
 * of the minimum ABI contract. callback_context may be null.
 */
uint32_t cleo_arm64_bootstrap_runtime_v1(
    const cleo_arm64_runtime_api_v1* runtime_api,
    const cleo_arm64_host_api_v1* host_api,
    const cleo_arm64_game_descriptor_v1* expected_game,
    cleo_arm64_script_lifecycle_callback_v1 lifecycle_callback,
    void* callback_context,
    void** runtime_instance);

#ifdef __cplusplus
} /* extern "C" */
#endif
