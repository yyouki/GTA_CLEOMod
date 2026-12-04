#include "utility_opcode_execution.h"

#include <cstring>

namespace cleomod {
namespace scm_vm {
namespace {

bool Usable(const cleo_arm64_host_api_v1* api, void* script) {
    return api != nullptr && script != nullptr &&
           api->read_param != nullptr && api->get_script_variable != nullptr;
}

bool ReadValue(
    const cleo_arm64_host_api_v1* api, void* script, uint32_t* value) {
    if (value == nullptr) return false;
    const cleo_arm64_data_v1* parameter =
        api->read_param(api->context, script);
    if (parameter == nullptr) return false;
    *value = parameter->u;
    return true;
}

cleo_arm64_data_v1* ReadVariable(
    const cleo_arm64_host_api_v1* api, void* script) {
    return api->get_script_variable(api->context, script);
}

constexpr uint32_t kMaxMemoryAccessSize = 4U;

}  // namespace

ScmMemoryAccess MakeVirtualAddressMemoryAccess(
    ::cleomod::abi::ScmVirtualAddressSpace* address_space) noexcept {
    ScmMemoryAccess access = {};
    access.context = address_space;
    access.resolve_range = [](
        void* context, uint32_t scm_address, size_t size,
        uintptr_t* native_address) {
        if (context == nullptr || native_address == nullptr) return false;
        return static_cast<::cleomod::abi::ScmVirtualAddressSpace*>(context)
            ->ResolveRange(scm_address, size, *native_address);
    };
    return access;
}

uint32_t ScmStringHash(const std::string& text) noexcept {
    if (text.empty()) return 0U;
    uint32_t hash = 0U;
    for (unsigned char character : text) {
        hash += character;
        hash += (hash << 10U);
        hash ^= (hash >> 6U);
    }
    hash += (hash << 3U);
    hash ^= (hash >> 11U);
    hash += (hash << 15U);
    return hash;
}

std::string ParseProcessCmdline(const char* data, size_t size) {
    if (data == nullptr || size == 0U) return {};
    size_t length = 0U;
    while (length < size && length < 255U && data[length] != '\0') {
        ++length;
    }
    return std::string(data, length);
}

UtilityOpcodeStatus ExecuteSetMutexVar(
    const cleo_arm64_host_api_v1* api, void* script,
    ScmMutexVariableStore* store) {
    if (!Usable(api, script) || store == nullptr) {
        return UtilityOpcodeStatus::kOperandReadFailed;
    }
    uint32_t id = 0U;
    uint32_t value = 0U;
    if (!ReadValue(api, script, &id) || !ReadValue(api, script, &value)) {
        return UtilityOpcodeStatus::kOperandReadFailed;
    }
    return store->Set(id, value) ? UtilityOpcodeStatus::kOk
                                 : UtilityOpcodeStatus::kRejected;
}

UtilityOpcodeStatus ExecuteGetMutexVar(
    const cleo_arm64_host_api_v1* api, void* script,
    ScmMutexVariableStore* store) {
    if (!Usable(api, script) || store == nullptr) {
        return UtilityOpcodeStatus::kOperandReadFailed;
    }
    cleo_arm64_data_v1* destination = ReadVariable(api, script);
    uint32_t id = 0U;
    if (destination == nullptr || !ReadValue(api, script, &id)) {
        return UtilityOpcodeStatus::kOperandReadFailed;
    }
    destination->u = store->Get(id);
    return UtilityOpcodeStatus::kOk;
}

UtilityOpcodeStatus ExecuteGetGameVersionEx(
    const cleo_arm64_host_api_v1* api, void* script,
    const ScmGameVersionInfo& info) {
    if (!Usable(api, script)) return UtilityOpcodeStatus::kOperandReadFailed;
    cleo_arm64_data_v1* id = ReadVariable(api, script);
    cleo_arm64_data_v1* version = ReadVariable(api, script);
    cleo_arm64_data_v1* version_code = ReadVariable(api, script);
    if (id == nullptr || version == nullptr || version_code == nullptr) {
        return UtilityOpcodeStatus::kOperandReadFailed;
    }
    id->u = ScmStringHash(info.package_name);
    version->u = ScmStringHash(info.version_name);
    version_code->u = static_cast<uint32_t>(
        static_cast<uint64_t>(info.version_code));
    return UtilityOpcodeStatus::kOk;
}

UtilityOpcodeStatus ExecuteReadMemory(
    const cleo_arm64_host_api_v1* api, void* script,
    const ScmMemoryAccess& memory) {
    if (!Usable(api, script)) return UtilityOpcodeStatus::kOperandReadFailed;
    cleo_arm64_data_v1* destination = ReadVariable(api, script);
    uint32_t address = 0U;
    uint32_t size = 0U;
    uint32_t correct_image_base = 0U;
    if (destination == nullptr || !ReadValue(api, script, &address) ||
        !ReadValue(api, script, &size) ||
        !ReadValue(api, script, &correct_image_base)) {
        return UtilityOpcodeStatus::kOperandReadFailed;
    }

    destination->u = 0U;
    if (correct_image_base != 0U || size > kMaxMemoryAccessSize ||
        (size != 0U && memory.resolve_range == nullptr)) {
        return UtilityOpcodeStatus::kRejected;
    }
    if (size == 0U) return UtilityOpcodeStatus::kOk;

    uintptr_t native_address = 0U;
    if (!memory.resolve_range(
            memory.context, address, size, &native_address) ||
        native_address == 0U) {
        return UtilityOpcodeStatus::kRejected;
    }

    uint8_t bytes[kMaxMemoryAccessSize] = {};
    std::memcpy(bytes, reinterpret_cast<const void*>(native_address), size);
    for (uint32_t index = 0U; index < size; ++index) {
        destination->u |= static_cast<uint32_t>(bytes[index]) << (8U * index);
    }
    return UtilityOpcodeStatus::kOk;
}

UtilityOpcodeStatus ExecuteWriteMemory(
    const cleo_arm64_host_api_v1* api, void* script,
    const ScmMemoryAccess& memory) {
    if (!Usable(api, script)) return UtilityOpcodeStatus::kOperandReadFailed;
    uint32_t address = 0U;
    uint32_t value = 0U;
    uint32_t size = 0U;
    uint32_t correct_image_base = 0U;
    uint32_t protect = 0U;
    if (!ReadValue(api, script, &address) || !ReadValue(api, script, &value) ||
        !ReadValue(api, script, &size) ||
        !ReadValue(api, script, &correct_image_base) ||
        !ReadValue(api, script, &protect)) {
        return UtilityOpcodeStatus::kOperandReadFailed;
    }

    (void)protect;
    if (correct_image_base != 0U || size > kMaxMemoryAccessSize ||
        (size != 0U && memory.resolve_range == nullptr)) {
        return UtilityOpcodeStatus::kRejected;
    }
    if (size == 0U) return UtilityOpcodeStatus::kOk;

    uintptr_t native_address = 0U;
    if (!memory.resolve_range(
            memory.context, address, size, &native_address) ||
        native_address == 0U) {
        return UtilityOpcodeStatus::kRejected;
    }

    uint8_t bytes[kMaxMemoryAccessSize] = {};
    for (uint32_t index = 0U; index < size; ++index) {
        bytes[index] = static_cast<uint8_t>(
            (value >> (8U * index)) & 0xFFU);
    }
    std::memcpy(reinterpret_cast<void*>(native_address), bytes, size);
    return UtilityOpcodeStatus::kOk;
}

UtilityOpcodeStatus ExecuteUnsupportedImageOpcode() noexcept {
    return UtilityOpcodeStatus::kUnsupported;
}

ScmMutexVariableStore& ProcessMutexVariables() noexcept {
    static ScmMutexVariableStore store;
    return store;
}

}  // namespace scm_vm
}  // namespace cleomod
