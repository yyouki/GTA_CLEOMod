#include "utility_opcode_execution.h"
#include <cstring>
namespace cleomod { namespace scm_vm { namespace {
bool Usable(const cleo_arm64_host_api_v1* a, void* s) {
    return a && s && a->read_param && a->get_script_variable;
}
bool ReadValue(const cleo_arm64_host_api_v1* a, void* s, uint32_t* out) {
    const auto* p=a->read_param(a->context,s); if(!p||!out)return false; *out=p->u; return true;
}
cleo_arm64_data_v1* ReadVariable(const cleo_arm64_host_api_v1* a, void* s) {
    return a->get_script_variable(a->context,s);
}
constexpr uint32_t kMaxSize=4U;
}
ScmMemoryAccess MakeVirtualAddressMemoryAccess(::cleomod::abi::ScmVirtualAddressSpace* space) noexcept {
    ScmMemoryAccess a{}; a.context=space;
    a.resolve_range=[](void* c,uint32_t address,size_t size,uintptr_t* out) {
        return c && out && static_cast<::cleomod::abi::ScmVirtualAddressSpace*>(c)->ResolveRange(address,size,*out);
    };
    return a;
}
uint32_t ScmStringHash(const std::string& s) noexcept {
    uint32_t h=0; for(unsigned char ch:s){h+=ch;h+=(h<<10U);h^=(h>>6U);} 
    if (s.empty()) return 0U;
    h += (h << 3U);
    h ^= (h >> 11U);
    h += (h << 15U);
    return h;
}
std::string ParseProcessCmdline(const char* p,size_t n) {
    if(!p||!n)return {}; size_t i=0; while(i<n&&i<255U&&p[i]!='\0')++i; return std::string(p,i);
}
UtilityOpcodeStatus ExecuteSetMutexVar(const cleo_arm64_host_api_v1* a,void* s,ScmMutexVariableStore* store) {
    if(!Usable(a,s)||!store)return UtilityOpcodeStatus::kOperandReadFailed;
    uint32_t id=0,v=0; if(!ReadValue(a,s,&id)||!ReadValue(a,s,&v))return UtilityOpcodeStatus::kOperandReadFailed;
    return store->Set(id,v)?UtilityOpcodeStatus::kOk:UtilityOpcodeStatus::kRejected;
}
UtilityOpcodeStatus ExecuteGetMutexVar(const cleo_arm64_host_api_v1* a,void* s,ScmMutexVariableStore* store) {
    if(!Usable(a,s)||!store)return UtilityOpcodeStatus::kOperandReadFailed;
    auto* dest=ReadVariable(a,s); uint32_t id=0;
    if(!dest||!ReadValue(a,s,&id))return UtilityOpcodeStatus::kOperandReadFailed;
    dest->u=store->Get(id); return UtilityOpcodeStatus::kOk;
}
UtilityOpcodeStatus ExecuteGetGameVersionEx(const cleo_arm64_host_api_v1* a,void* s,const ScmGameVersionInfo& info) {
    if(!Usable(a,s))return UtilityOpcodeStatus::kOperandReadFailed;
    auto* id=ReadVariable(a,s); auto* ver=ReadVariable(a,s); auto* code=ReadVariable(a,s);
    if(!id||!ver||!code)return UtilityOpcodeStatus::kOperandReadFailed;
    id->u=ScmStringHash(info.package_name);ver->u=ScmStringHash(info.version_name);
    code->u=static_cast<uint32_t>(static_cast<uint64_t>(info.version_code));return UtilityOpcodeStatus::kOk;
}
UtilityOpcodeStatus ExecuteReadMemory(const cleo_arm64_host_api_v1* a,void* s,const ScmMemoryAccess& m) {
    if(!Usable(a,s))return UtilityOpcodeStatus::kOperandReadFailed;
    auto* dest=ReadVariable(a,s);uint32_t addr=0,size=0,ib=0;
    if(!dest||!ReadValue(a,s,&addr)||!ReadValue(a,s,&size)||!ReadValue(a,s,&ib))return UtilityOpcodeStatus::kOperandReadFailed;
    dest->u=0;if(ib||size>kMaxSize||(size&&!m.resolve_range))return UtilityOpcodeStatus::kRejected;
    if (!size) return UtilityOpcodeStatus::kOk;
    uintptr_t native = 0U;
    if(!m.resolve_range(m.context,addr,size,&native)||!native)return UtilityOpcodeStatus::kRejected;
    uint8_t bytes[kMaxSize]={};std::memcpy(bytes,reinterpret_cast<const void*>(native),size);
    for(uint32_t i=0;i<size;++i)dest->u|=static_cast<uint32_t>(bytes[i])<<(8U*i);
    return UtilityOpcodeStatus::kOk;
}
UtilityOpcodeStatus ExecuteWriteMemory(const cleo_arm64_host_api_v1* a,void* s,const ScmMemoryAccess& m) {
    if(!Usable(a,s))return UtilityOpcodeStatus::kOperandReadFailed;
    uint32_t addr=0,v=0,size=0,ib=0,protect=0;
    if(!ReadValue(a,s,&addr)||!ReadValue(a,s,&v)||!ReadValue(a,s,&size)||!ReadValue(a,s,&ib)||!ReadValue(a,s,&protect))return UtilityOpcodeStatus::kOperandReadFailed;
    (void)protect;if(ib||size>kMaxSize||(size&&!m.resolve_range))return UtilityOpcodeStatus::kRejected;
    if(!size)return UtilityOpcodeStatus::kOk;uintptr_t native=0;
    if(!m.resolve_range(m.context,addr,size,&native)||!native)return UtilityOpcodeStatus::kRejected;
    uint8_t bytes[kMaxSize]={};for(uint32_t i=0;i<size;++i)bytes[i]=static_cast<uint8_t>((v>>(8U*i))&0xFFU);
    std::memcpy(reinterpret_cast<void*>(native),bytes,size);return UtilityOpcodeStatus::kOk;
}
UtilityOpcodeStatus ExecuteUnsupportedImageOpcode() noexcept{return UtilityOpcodeStatus::kUnsupported;}
ScmMutexVariableStore& ProcessMutexVariables() noexcept{static ScmMutexVariableStore s;return s;}
} }
