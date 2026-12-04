#pragma once
#include "../arm64/cleo_arm64_runtime_api.h"
#include "../scm_virtual_address_space.h"
#include "scm_mutex_variable_store.h"
#include <cstddef>
#include <cstdint>
#include <string>
namespace cleomod { namespace scm_vm {
enum class UtilityOpcodeStatus { kOk, kOperandReadFailed, kRejected, kUnsupported };
struct ScmMemoryAccess {
    void* context = nullptr;
    bool (*resolve_range)(void*, uint32_t, size_t, uintptr_t*) = nullptr;
};
ScmMemoryAccess MakeVirtualAddressMemoryAccess(::cleomod::abi::ScmVirtualAddressSpace*) noexcept;
struct ScmGameVersionInfo { std::string package_name; std::string version_name; int64_t version_code = 0; };
uint32_t ScmStringHash(const std::string&) noexcept;
std::string ParseProcessCmdline(const char*, size_t);
UtilityOpcodeStatus ExecuteSetMutexVar(const cleo_arm64_host_api_v1*, void*, ScmMutexVariableStore*);
UtilityOpcodeStatus ExecuteGetMutexVar(const cleo_arm64_host_api_v1*, void*, ScmMutexVariableStore*);
UtilityOpcodeStatus ExecuteGetGameVersionEx(const cleo_arm64_host_api_v1*, void*, const ScmGameVersionInfo&);
UtilityOpcodeStatus ExecuteReadMemory(const cleo_arm64_host_api_v1*, void*, const ScmMemoryAccess&);
UtilityOpcodeStatus ExecuteWriteMemory(const cleo_arm64_host_api_v1*, void*, const ScmMemoryAccess&);
UtilityOpcodeStatus ExecuteUnsupportedImageOpcode() noexcept;
ScmMutexVariableStore& ProcessMutexVariables() noexcept;
} }
