#include "../runtime/arm64/runtime_api_bootstrap.h"

#include <cassert>
#include <cstddef>
#include <cstdint>

namespace {

cleo_arm64_game_descriptor_v1 g_actual_game = {};
int32_t g_query_status = 0;
int g_descriptor_calls = 0;
int32_t g_initialize_status = 0;
bool g_return_partial_instance = false;
int32_t g_self_test_status = 0;
uint32_t g_self_test_mask = CLEO_ARM64_RUNTIME_SELF_TEST_REQUIRED_MASK;
int32_t g_subscribe_status = 0;
int32_t g_register_status = 0;
int g_initialize_calls = 0;
int g_shutdown_calls = 0;
int g_self_test_calls = 0;
int g_subscribe_calls = 0;
int g_register_calls = 0;

uintptr_t GetSymbol(void*, const char*) {
    return static_cast<uintptr_t>(0x1000);
}

int32_t RegisterOpcode(void*, uint16_t, cleo_arm64_opcode_handler_v1) {
    return 1;
}

int32_t RegisterOpcodeFunction(void*, const char*,
                               cleo_arm64_opcode_handler_v1) {
    return 1;
}

cleo_arm64_data_v1* ReadParam(void*, void*) {
    static cleo_arm64_data_v1 value = {};
    return &value;
}

cleo_arm64_data_v1* GetScriptVariable(void*, void*) {
    static cleo_arm64_data_v1 value = {};
    return &value;
}

int32_t ResolveScmAddress(void*, uint32_t, size_t, uintptr_t* result) {
    if (result == nullptr) return 0;
    *result = static_cast<uintptr_t>(0x1000);
    return 1;
}

int32_t EncodeNativeAddress(void*, uintptr_t, size_t, uintptr_t,
                            uint32_t* result) {
    if (result == nullptr) return 0;
    *result = 0x80000000U;
    return 1;
}

int32_t ResolveNativeHandle(void*, int32_t, uint32_t, uintptr_t* result) {
    if (result == nullptr) return 0;
    *result = static_cast<uintptr_t>(0x2000);
    return 1;
}

int32_t ReleaseNativeHandle(void*, int32_t, uint32_t, uintptr_t* result) {
    if (result == nullptr) return 0;
    *result = static_cast<uintptr_t>(0x2000);
    return 1;
}

int32_t CallNative(void*, uintptr_t,
                   const cleo_arm64_native_argument_v1*, uint32_t,
                   cleo_arm64_native_result_v1*) {
    return 1;
}

cleo_arm64_host_api_v1 MakeHostApi() {
    cleo_arm64_host_api_v1 api = {};
    api.struct_size = sizeof(api);
    api.abi_version = CLEO_ARM64_RUNTIME_ABI_V1;
    api.context = reinterpret_cast<void*>(static_cast<uintptr_t>(0x4000));
    api.get_main_library_symbol = GetSymbol;
    api.register_opcode = RegisterOpcode;
    api.register_opcode_function = RegisterOpcodeFunction;
    api.read_param = ReadParam;
    api.get_script_variable = GetScriptVariable;
    api.resolve_scm_address = ResolveScmAddress;
    api.encode_native_address = EncodeNativeAddress;
    api.resolve_native_handle = ResolveNativeHandle;
    api.release_native_handle = ReleaseNativeHandle;
    api.call_native = CallNative;
    return api;
}

cleo_arm64_game_descriptor_v1 MakeGameDescriptor() {
    cleo_arm64_game_descriptor_v1 descriptor = {};
    descriptor.struct_size = sizeof(descriptor);
    descriptor.game_identifier = 2;
    descriptor.package_version_code = 20000;
    descriptor.script_vm_word_size = 4;
    descriptor.native_pointer_size = 8;
    descriptor.script_handle_size = 0x100;
    descriptor.script_handle_alignment = 8;
    descriptor.script_pool_entry_stride = 8;
    descriptor.main_library_build_id_hash = 0x12345678ULL;
    descriptor.package_name = "com.example.gtasa";
    descriptor.package_version = "2.00";
    descriptor.main_library_name = "libGTASA.so";
    descriptor.layout_identifier = "gtasa-20000-test-layout-v1";
    return descriptor;
}

int32_t GetGameDescriptor(cleo_arm64_game_descriptor_v1* descriptor) {
    ++g_descriptor_calls;
    if (g_query_status != 0) return g_query_status;
    if (descriptor == nullptr ||
        descriptor->struct_size < sizeof(cleo_arm64_game_descriptor_v1)) {
        return -1;
    }
    *descriptor = g_actual_game;
    return 0;
}

int32_t InitializeRuntime(const cleo_arm64_host_api_v1*, void** instance) {
    ++g_initialize_calls;
    if (instance != nullptr &&
        (g_initialize_status == 0 || g_return_partial_instance)) {
        *instance = reinterpret_cast<void*>(static_cast<uintptr_t>(0x3000));
    }
    return g_initialize_status;
}

void ShutdownRuntime(void*) {
    ++g_shutdown_calls;
}

int32_t RegisterOpcodes(void*) {
    ++g_register_calls;
    return g_register_status;
}

void LifecycleCallback(void*, uintptr_t, uint32_t) {}

int32_t SubscribeScriptLifecycle(
    void*, cleo_arm64_script_lifecycle_callback_v1 callback, void*) {
    ++g_subscribe_calls;
    return callback != nullptr ? g_subscribe_status : -1;
}

int32_t RunAbiSelfTest(void*, uint32_t* result_mask) {
    ++g_self_test_calls;
    if (result_mask != nullptr) *result_mask = g_self_test_mask;
    return g_self_test_status;
}

cleo_arm64_runtime_api_v1 MakeRuntimeApi() {
    constexpr uint64_t required_capabilities =
        CLEO_ARM64_CAP_TYPED_NATIVE_HANDLES |
        CLEO_ARM64_CAP_SCM_VIRTUAL_ADDRESSES |
        CLEO_ARM64_CAP_SCRIPT_LIFECYCLE_EVENTS |
        CLEO_ARM64_CAP_AAPCS64_INTEGER_CALLS |
        CLEO_ARM64_CAP_AAPCS64_FLOAT_CALLS |
        CLEO_ARM64_CAP_GAME_LAYOUT_DESCRIPTOR |
        CLEO_ARM64_CAP_RUNTIME_SELF_TEST;

    cleo_arm64_runtime_api_v1 api = {};
    api.struct_size = sizeof(api);
    api.abi_version = CLEO_ARM64_RUNTIME_ABI_V1;
    api.capability_flags = required_capabilities;
    api.get_game_descriptor = GetGameDescriptor;
    api.initialize = InitializeRuntime;
    api.shutdown = ShutdownRuntime;
    api.register_opcodes = RegisterOpcodes;
    api.subscribe_script_lifecycle = SubscribeScriptLifecycle;
    api.run_abi_self_test = RunAbiSelfTest;
    return api;
}

void ResetMocks() {
    g_actual_game = MakeGameDescriptor();
    g_query_status = 0;
    g_descriptor_calls = 0;
    g_initialize_status = 0;
    g_return_partial_instance = false;
    g_self_test_status = 0;
    g_self_test_mask = CLEO_ARM64_RUNTIME_SELF_TEST_REQUIRED_MASK;
    g_subscribe_status = 0;
    g_register_status = 0;
    g_initialize_calls = 0;
    g_shutdown_calls = 0;
    g_self_test_calls = 0;
    g_subscribe_calls = 0;
    g_register_calls = 0;
}

uint32_t Bootstrap(
    const cleo_arm64_runtime_api_v1& runtime,
    const cleo_arm64_host_api_v1& host,
    const cleo_arm64_game_descriptor_v1& expected,
    void** instance) {
    return cleo_arm64_bootstrap_runtime_v1(
        &runtime, &host, &expected, LifecycleCallback, nullptr, instance);
}

}  // namespace

int main() {
    auto host = MakeHostApi();
    auto runtime = MakeRuntimeApi();
    auto expected = MakeGameDescriptor();
    void* instance = reinterpret_cast<void*>(static_cast<uintptr_t>(0xDEAD));

    ResetMocks();
    assert(Bootstrap(runtime, host, expected, &instance) ==
           CLEO_ARM64_BOOTSTRAP_OK);
    assert(instance == reinterpret_cast<void*>(static_cast<uintptr_t>(0x3000)));
    assert(g_descriptor_calls == 1);
    assert(g_initialize_calls == 1);
    assert(g_self_test_calls == 1);
    assert(g_subscribe_calls == 1);
    assert(g_register_calls == 1);
    assert(g_shutdown_calls == 0);

    ResetMocks();
    auto missingCapability = runtime;
    missingCapability.capability_flags &= ~CLEO_ARM64_CAP_AAPCS64_FLOAT_CALLS;
    instance = reinterpret_cast<void*>(static_cast<uintptr_t>(0xDEAD));
    assert(Bootstrap(missingCapability, host, expected, &instance) ==
           CLEO_ARM64_BOOTSTRAP_INVALID_RUNTIME_API);
    assert(instance == nullptr);
    assert(g_descriptor_calls == 0);
    assert(g_initialize_calls == 0);

    ResetMocks();
    g_actual_game.main_library_build_id_hash++;
    instance = reinterpret_cast<void*>(static_cast<uintptr_t>(0xDEAD));
    assert(Bootstrap(runtime, host, expected, &instance) ==
           CLEO_ARM64_BOOTSTRAP_GAME_DESCRIPTOR_MISMATCH);
    assert(instance == nullptr);
    assert(g_initialize_calls == 0);

    ResetMocks();
    g_query_status = -1;
    assert(Bootstrap(runtime, host, expected, &instance) ==
           CLEO_ARM64_BOOTSTRAP_GAME_DESCRIPTOR_QUERY_FAILED);
    assert(g_initialize_calls == 0);

    ResetMocks();
    g_initialize_status = -1;
    g_return_partial_instance = true;
    assert(Bootstrap(runtime, host, expected, &instance) ==
           CLEO_ARM64_BOOTSTRAP_INITIALIZE_FAILED);
    assert(instance == nullptr);
    assert(g_shutdown_calls == 1);

    ResetMocks();
    g_self_test_mask &= ~CLEO_ARM64_RUNTIME_SELF_TEST_AAPCS64_FLOAT_CALL;
    assert(Bootstrap(runtime, host, expected, &instance) ==
           CLEO_ARM64_BOOTSTRAP_SELF_TEST_FAILED);
    assert(instance == nullptr);
    assert(g_shutdown_calls == 1);
    assert(g_subscribe_calls == 0);

    ResetMocks();
    g_subscribe_status = -1;
    assert(Bootstrap(runtime, host, expected, &instance) ==
           CLEO_ARM64_BOOTSTRAP_LIFECYCLE_SUBSCRIPTION_FAILED);
    assert(instance == nullptr);
    assert(g_shutdown_calls == 1);
    assert(g_register_calls == 0);

    ResetMocks();
    g_register_status = -1;
    assert(Bootstrap(runtime, host, expected, &instance) ==
           CLEO_ARM64_BOOTSTRAP_OPCODE_REGISTRATION_FAILED);
    assert(instance == nullptr);
    assert(g_shutdown_calls == 1);

    ResetMocks();
    assert(cleo_arm64_bootstrap_runtime_v1(
               &runtime, &host, &expected, nullptr, nullptr, &instance) ==
           CLEO_ARM64_BOOTSTRAP_INVALID_ARGUMENT);

    assert(cleo_arm64_bootstrap_runtime_v1(
               &runtime, &host, &expected, LifecycleCallback, nullptr,
               nullptr) == CLEO_ARM64_BOOTSTRAP_INVALID_ARGUMENT);
}
