#include "../runtime/arm64/runtime_api_validation.h"

#include <cassert>
#include <cstddef>
#include <cstdint>

namespace {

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
    *result = 0x1000;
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
    *result = 0x2000;
    return 1;
}

int32_t ReleaseNativeHandle(void*, int32_t, uint32_t, uintptr_t* result) {
    if (result == nullptr) return 0;
    *result = 0x2000;
    return 1;
}

int32_t CallNative(void*, uintptr_t,
                   const cleo_arm64_native_argument_v1*, uint32_t,
                   cleo_arm64_native_result_v1*) {
    return 1;
}

int32_t GetGameDescriptor(cleo_arm64_game_descriptor_v1*) {
    return 0;
}

int32_t InitializeRuntime(const cleo_arm64_host_api_v1*, void** instance) {
    if (instance != nullptr) *instance = reinterpret_cast<void*>(static_cast<uintptr_t>(0x3000));
    return 0;
}

void ShutdownRuntime(void*) {}

int32_t RegisterOpcodes(void*) {
    return 0;
}

int32_t SubscribeScriptLifecycle(
    void*, cleo_arm64_script_lifecycle_callback_v1, void*) {
    return 0;
}

int32_t RunAbiSelfTest(void*, uint32_t* result_mask) {
    if (result_mask != nullptr) *result_mask = 0xFFFFFFFFU;
    return 0;
}

constexpr uint64_t kRequiredCapabilities =
    CLEO_ARM64_CAP_TYPED_NATIVE_HANDLES |
    CLEO_ARM64_CAP_SCM_VIRTUAL_ADDRESSES |
    CLEO_ARM64_CAP_SCRIPT_LIFECYCLE_EVENTS |
    CLEO_ARM64_CAP_AAPCS64_INTEGER_CALLS |
    CLEO_ARM64_CAP_AAPCS64_FLOAT_CALLS |
    CLEO_ARM64_CAP_GAME_LAYOUT_DESCRIPTOR |
    CLEO_ARM64_CAP_RUNTIME_SELF_TEST;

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
    descriptor.game_identifier = 2;  // GTASA in the legacy CLEO identifier set.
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

cleo_arm64_runtime_api_v1 MakeRuntimeApi() {
    cleo_arm64_runtime_api_v1 api = {};
    api.struct_size = sizeof(api);
    api.abi_version = CLEO_ARM64_RUNTIME_ABI_V1;
    api.capability_flags = kRequiredCapabilities;
    api.get_game_descriptor = GetGameDescriptor;
    api.initialize = InitializeRuntime;
    api.shutdown = ShutdownRuntime;
    api.register_opcodes = RegisterOpcodes;
    api.subscribe_script_lifecycle = SubscribeScriptLifecycle;
    api.run_abi_self_test = RunAbiSelfTest;
    return api;
}

}  // namespace

int main() {
    auto host = MakeHostApi();
    auto game = MakeGameDescriptor();
    auto runtime = MakeRuntimeApi();

    assert(cleo_arm64_validate_host_api_v1(&host) ==
           CLEO_ARM64_VALIDATION_OK);
    assert(cleo_arm64_validate_game_descriptor_v1(&game) ==
           CLEO_ARM64_VALIDATION_OK);
    assert(cleo_arm64_validate_runtime_v1(&runtime, &host, &game) ==
           CLEO_ARM64_VALIDATION_OK);

    assert(cleo_arm64_validate_runtime_v1(nullptr, &host, &game) ==
           CLEO_ARM64_VALIDATION_NULL_ARGUMENT);

    auto invalidHost = host;
    invalidHost.abi_version = 2;
    assert(cleo_arm64_validate_host_api_v1(&invalidHost) ==
           CLEO_ARM64_VALIDATION_ABI_VERSION);

    invalidHost = host;
    invalidHost.struct_size = sizeof(invalidHost) - 1;
    assert(cleo_arm64_validate_host_api_v1(&invalidHost) ==
           CLEO_ARM64_VALIDATION_STRUCT_SIZE);

    invalidHost = host;
    invalidHost.call_native = nullptr;
    assert(cleo_arm64_validate_host_api_v1(&invalidHost) ==
           CLEO_ARM64_VALIDATION_MISSING_CALLBACK);

    auto invalidGame = game;
    invalidGame.script_vm_word_size = 8;
    assert(cleo_arm64_validate_game_descriptor_v1(&invalidGame) ==
           CLEO_ARM64_VALIDATION_VM_WORD_SIZE);

    invalidGame = game;
    invalidGame.native_pointer_size = 4;
    assert(cleo_arm64_validate_game_descriptor_v1(&invalidGame) ==
           CLEO_ARM64_VALIDATION_NATIVE_POINTER_SIZE);

    invalidGame = game;
    invalidGame.script_handle_alignment = 3;
    assert(cleo_arm64_validate_game_descriptor_v1(&invalidGame) ==
           CLEO_ARM64_VALIDATION_SCRIPT_LAYOUT);

    invalidGame = game;
    invalidGame.script_handle_size = 0;
    assert(cleo_arm64_validate_game_descriptor_v1(&invalidGame) ==
           CLEO_ARM64_VALIDATION_SCRIPT_LAYOUT);

    invalidGame = game;
    invalidGame.main_library_build_id_hash = 0;
    assert(cleo_arm64_validate_game_descriptor_v1(&invalidGame) ==
           CLEO_ARM64_VALIDATION_BUILD_ID);

    invalidGame = game;
    invalidGame.package_name = "";
    assert(cleo_arm64_validate_game_descriptor_v1(&invalidGame) ==
           CLEO_ARM64_VALIDATION_GAME_IDENTITY);

    auto invalidRuntime = runtime;
    invalidRuntime.abi_version = 2;
    assert(cleo_arm64_validate_runtime_v1(
               &invalidRuntime, &host, &game) ==
           CLEO_ARM64_VALIDATION_ABI_VERSION);

    invalidRuntime = runtime;
    invalidRuntime.capability_flags &=
        ~static_cast<uint64_t>(CLEO_ARM64_CAP_AAPCS64_FLOAT_CALLS);
    assert(cleo_arm64_validate_runtime_v1(
               &invalidRuntime, &host, &game) ==
           CLEO_ARM64_VALIDATION_MISSING_CAPABILITY);

    invalidRuntime = runtime;
    invalidRuntime.register_opcodes = nullptr;
    assert(cleo_arm64_validate_runtime_v1(
               &invalidRuntime, &host, &game) ==
           CLEO_ARM64_VALIDATION_MISSING_CALLBACK);

    invalidRuntime = runtime;
    invalidRuntime.struct_size = sizeof(invalidRuntime) - 1;
    assert(cleo_arm64_validate_runtime_v1(
               &invalidRuntime, &host, &game) ==
           CLEO_ARM64_VALIDATION_STRUCT_SIZE);

    return 0;
}
