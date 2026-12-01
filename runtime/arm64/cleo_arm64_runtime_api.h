#pragma once

/*
 * Proposed public ABI between CLEOMod and a replacement AArch64 CLEO core.
 *
 * This is an interface contract only. No runtime currently implements or
 * exports cleo_arm64_runtime_get_api_v1().
 */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CLEO_ARM64_RUNTIME_ABI_V1 1U
#define CLEO_ARM64_RUNTIME_API_SYMBOL_V1 "cleo_arm64_runtime_get_api_v1"

typedef union cleo_arm64_data_v1 {
    int32_t i;
    uint32_t u;
    float f;
} cleo_arm64_data_v1;

typedef void (*cleo_arm64_opcode_handler_v1)(
    void* script_handle,
    uint32_t* instruction_pointer,
    uint16_t opcode,
    const char* opcode_name);

typedef enum cleo_arm64_runtime_capability_v1 {
    CLEO_ARM64_CAP_TYPED_NATIVE_HANDLES = 1U << 0,
    CLEO_ARM64_CAP_SCM_VIRTUAL_ADDRESSES = 1U << 1,
    CLEO_ARM64_CAP_SCRIPT_LIFECYCLE_EVENTS = 1U << 2,
    CLEO_ARM64_CAP_AAPCS64_INTEGER_CALLS = 1U << 3,
    CLEO_ARM64_CAP_AAPCS64_FLOAT_CALLS = 1U << 4,
    CLEO_ARM64_CAP_GAME_LAYOUT_DESCRIPTOR = 1U << 5,
    CLEO_ARM64_CAP_RUNTIME_SELF_TEST = 1U << 6
} cleo_arm64_runtime_capability_v1;

typedef enum cleo_arm64_runtime_self_test_v1 {
    CLEO_ARM64_RUNTIME_SELF_TEST_ABI = 1U << 0,
    CLEO_ARM64_RUNTIME_SELF_TEST_SCM_WORD_WIDTH = 1U << 1,
    CLEO_ARM64_RUNTIME_SELF_TEST_NATIVE_POINTER_WIDTH = 1U << 2,
    CLEO_ARM64_RUNTIME_SELF_TEST_TYPED_HANDLES = 1U << 3,
    CLEO_ARM64_RUNTIME_SELF_TEST_SCM_VIRTUAL_ADDRESSES = 1U << 4,
    CLEO_ARM64_RUNTIME_SELF_TEST_AAPCS64_INTEGER_CALL = 1U << 5,
    CLEO_ARM64_RUNTIME_SELF_TEST_AAPCS64_FLOAT_CALL = 1U << 6
} cleo_arm64_runtime_self_test_v1;

#define CLEO_ARM64_RUNTIME_SELF_TEST_REQUIRED_MASK ((1U << 7) - 1U)

typedef enum cleo_arm64_script_lifecycle_event_v1 {
    CLEO_ARM64_SCRIPT_CREATED = 1,
    CLEO_ARM64_SCRIPT_STARTED = 2,
    CLEO_ARM64_SCRIPT_TERMINATING = 3,
    CLEO_ARM64_SCRIPT_TERMINATED = 4,
    CLEO_ARM64_SCRIPTS_RESET = 5
} cleo_arm64_script_lifecycle_event_v1;

typedef void (*cleo_arm64_script_lifecycle_callback_v1)(
    void* callback_context,
    uintptr_t native_script_handle,
    uint32_t lifecycle_event);

typedef enum cleo_arm64_native_handle_kind_v1 {
    CLEO_ARM64_HANDLE_FILE = 1,
    CLEO_ARM64_HANDLE_DYNAMIC_LIBRARY = 2,
    CLEO_ARM64_HANDLE_SCRIPT = 3,
    CLEO_ARM64_HANDLE_ALLOCATION = 4,
    CLEO_ARM64_HANDLE_FUNCTION = 5,
    CLEO_ARM64_HANDLE_VARIABLE = 6,
    CLEO_ARM64_HANDLE_DIRECTORY_SCAN = 7
} cleo_arm64_native_handle_kind_v1;

typedef enum cleo_arm64_native_argument_kind_v1 {
    CLEO_ARM64_ARGUMENT_I32 = 1,
    CLEO_ARM64_ARGUMENT_U32 = 2,
    CLEO_ARM64_ARGUMENT_F32 = 3,
    CLEO_ARM64_ARGUMENT_POINTER = 4
} cleo_arm64_native_argument_kind_v1;

typedef union cleo_arm64_native_argument_value_v1 {
    int32_t i32;
    uint32_t u32;
    float f32;
    uintptr_t pointer;
} cleo_arm64_native_argument_value_v1;

typedef struct cleo_arm64_native_argument_v1 {
    uint32_t kind;
    uint32_t reserved;
    cleo_arm64_native_argument_value_v1 value;
} cleo_arm64_native_argument_v1;

/*
 * Set kind to the expected scalar return type; reserved must be zero.
 * A null result pointer means the native return value is ignored.
 */
typedef struct cleo_arm64_native_result_v1 {
    uint32_t kind;
    uint32_t reserved;
    cleo_arm64_native_argument_value_v1 value;
} cleo_arm64_native_result_v1;

typedef struct cleo_arm64_game_descriptor_v1 {
    uint32_t struct_size;
    uint32_t game_identifier;
    uint32_t package_version_code;
    uint32_t script_vm_word_size;
    uint32_t native_pointer_size;
    uint32_t script_handle_size;
    uint32_t script_handle_alignment;
    uint32_t script_pool_entry_stride;
    uint64_t main_library_build_id_hash;
    const char* package_name;
    const char* package_version;
    const char* main_library_name;
    const char* layout_identifier;
} cleo_arm64_game_descriptor_v1;

typedef struct cleo_arm64_host_api_v1 {
    uint32_t struct_size;
    uint32_t abi_version;
    void* context;

    /* Native symbol lookup and opcode registration. */
    uintptr_t (*get_main_library_symbol)(
        void* context, const char* symbol_name);
    int32_t (*register_opcode)(
        void* context,
        uint16_t opcode,
        cleo_arm64_opcode_handler_v1 handler);
    int32_t (*register_opcode_function)(
        void* context,
        const char* name,
        cleo_arm64_opcode_handler_v1 handler);

    /* VM access. Returned parameter data is valid only for the documented
       parameter-read lifetime; variable-slot pointers remain native pointers. */
    cleo_arm64_data_v1* (*read_param)(void* context, void* script_handle);
    cleo_arm64_data_v1* (*get_script_variable)(
        void* context, void* script_handle);

    /* Explicit conversion between 32-bit SCM aliases and native addresses. */
    int32_t (*resolve_scm_address)(
        void* context,
        uint32_t scm_address,
        size_t required_size,
        uintptr_t* native_address);
    int32_t (*encode_native_address)(
        void* context,
        uintptr_t native_address,
        size_t mapped_size,
        uintptr_t owner_native_value,
        uint32_t* scm_address);

    /* Opaque native handles. Implementations must validate kind and generation. */
    int32_t (*resolve_native_handle)(
        void* context,
        int32_t scm_handle,
        uint32_t expected_kind,
        uintptr_t* native_value);
    int32_t (*release_native_handle)(
        void* context,
        int32_t scm_handle,
        uint32_t expected_kind,
        uintptr_t* native_value);

    /* Scalar native-call entry: I32/U32/F32/pointer args and scalar results.
       F64, aggregates, vectors and variadic signatures are outside ABI v1. */
    int32_t (*call_native)(
        void* context,
        uintptr_t function_address,
        const cleo_arm64_native_argument_v1* arguments,
        uint32_t argument_count,
        cleo_arm64_native_result_v1* result);
} cleo_arm64_host_api_v1;

typedef struct cleo_arm64_runtime_api_v1 {
    uint32_t struct_size;
    uint32_t abi_version;
    uint64_t capability_flags;

    /* Returns 0 only when the descriptor is fully populated. */
    int32_t (*get_game_descriptor)(
        cleo_arm64_game_descriptor_v1* descriptor);

    /* Rejects any host API or game descriptor not explicitly supported. */
    int32_t (*initialize)(
        const cleo_arm64_host_api_v1* host_api,
        void** runtime_instance);
    void (*shutdown)(void* runtime_instance);

    /* Returns 0 only when opcode dispatch and script VM hooks are installed. */
    int32_t (*register_opcodes)(void* runtime_instance);

    /* Subscribe to script lifecycle events. The native handle is valid only
       for the documented event lifetime and must not be retained as an SCM
       word without going through the host's handle/alias APIs. */
    int32_t (*subscribe_script_lifecycle)(
        void* runtime_instance,
        cleo_arm64_script_lifecycle_callback_v1 callback,
        void* callback_context);

    /* Optional deterministic self-test for the public ABI and VM adapter. */
    int32_t (*run_abi_self_test)(
        void* runtime_instance,
        uint32_t* test_result_mask);
} cleo_arm64_runtime_api_v1;

typedef const cleo_arm64_runtime_api_v1*
    (*cleo_arm64_runtime_get_api_v1_fn)(void);

/* The producer must export this exact symbol from its AArch64 shared library. */
const cleo_arm64_runtime_api_v1* cleo_arm64_runtime_get_api_v1(void);

#ifdef __cplusplus
} /* extern "C" */

static_assert(sizeof(cleo_arm64_data_v1) == 4,
              "SCM VM data words must remain 32-bit.");
static_assert(sizeof(uintptr_t) == 8,
              "This public contract is for AArch64 only.");
static_assert(sizeof(((cleo_arm64_native_argument_value_v1*)0)->pointer) == 8,
              "Native pointer arguments must be 64-bit.");
#endif
