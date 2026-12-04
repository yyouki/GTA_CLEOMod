#include "runtime/cleo_vm/utility_opcode_execution.h"
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"CHECK %s:%d: %s\\n",__FILE__,__LINE__,#x);std::abort();}}while(false)
namespace {
using namespace cleomod::scm_vm;
struct Op{cleo_arm64_data_v1* var;uint32_t value;};
struct Script{std::vector<Op> ops;size_t pos=0;cleo_arm64_data_v1 slot={};};
void Fill(Script& s,std::initializer_list<Op> a){for(auto x:a)s.ops.push_back(x);}
cleo_arm64_data_v1* Read(void*,void* p){auto& s=*static_cast<Script*>(p);if(s.pos>=s.ops.size())return nullptr;auto o=s.ops[s.pos++];s.slot.u=o.var?o.var->u:o.value;return &s.slot;}
cleo_arm64_data_v1* Var(void*,void* p){auto& s=*static_cast<Script*>(p);if(s.pos>=s.ops.size())return nullptr;return s.ops[s.pos++].var;}
cleo_arm64_host_api_v1 Api(){cleo_arm64_host_api_v1 a={};a.struct_size=sizeof(a);a.abi_version=CLEO_ARM64_RUNTIME_ABI_V1;a.read_param=Read;a.get_script_variable=Var;return a;}
Op C(uint32_t x){return {nullptr,x};} Op V(cleo_arm64_data_v1* p){return {p,0};}
void TestMutex(){auto a=Api();ScmMutexVariableStore store;Script s;Fill(s,{C(5),C(0xAABBCCDD)});CHECK(ExecuteSetMutexVar(&a,&s,&store)==UtilityOpcodeStatus::kOk);cleo_arm64_data_v1 d={};Script g;Fill(g,{V(&d),C(5)});CHECK(ExecuteGetMutexVar(&a,&g,&store)==UtilityOpcodeStatus::kOk&&d.u==0xAABBCCDD);store.Clear();CHECK(store.Get(5)==0);}
void TestVersion(){auto a=Api();ScmGameVersionInfo i;i.package_name="com.rockstargames.gtasa";i.version_name="2.10";i.version_code=0x100000005LL;cleo_arm64_data_v1 x={},y={},z={};Script s;Fill(s,{V(&x),V(&y),V(&z)});CHECK(ExecuteGetGameVersionEx(&a,&s,i)==UtilityOpcodeStatus::kOk);CHECK(x.u==0x53DF4287U&&y.u==0xB14DD2BCU&&z.u==5U);}
void TestMemory(){auto a=Api();cleomod::abi::ScmVirtualAddressSpace space;auto m=MakeVirtualAddressMemoryAccess(&space);std::array<uint8_t,48> b{};b.fill(0xCC);for(int i=0;i<16;i++)b[8+i]=static_cast<uint8_t>(i+1);uint32_t base=0;CHECK(space.Map(reinterpret_cast<uintptr_t>(b.data()+8),16,base));cleo_arm64_data_v1 d={};Script r;Fill(r,{V(&d),C(base),C(4),C(0)});CHECK(ExecuteReadMemory(&a,&r,m)==UtilityOpcodeStatus::kOk&&d.u==0x04030201U);Script bad;Fill(bad,{V(&d),C(base+15),C(2),C(0)});CHECK(ExecuteReadMemory(&a,&bad,m)==UtilityOpcodeStatus::kRejected&&d.u==0);auto before=b;Script w;Fill(w,{C(base+4),C(0xA1B2C3D4),C(4),C(0),C(0)});CHECK(ExecuteWriteMemory(&a,&w,m)==UtilityOpcodeStatus::kOk&&b[12]==0xD4&&b[15]==0xA1);auto changed=b;Script denied;Fill(denied,{C(base+15),C(0xFFFF),C(2),C(0),C(0)});CHECK(ExecuteWriteMemory(&a,&denied,m)==UtilityOpcodeStatus::kRejected&&b==changed);Script large;Fill(large,{V(&d),C(base),C(5),C(0)});CHECK(ExecuteReadMemory(&a,&large,m)==UtilityOpcodeStatus::kRejected);CHECK(space.Unmap(base));Script stale;Fill(stale,{V(&d),C(base),C(1),C(0)});CHECK(ExecuteReadMemory(&a,&stale,m)==UtilityOpcodeStatus::kRejected);CHECK(b[0]==0xCC&&b[7]==0xCC&&b[24]==0xCC);}
void TestHelpers(){CHECK(ScmStringHash("")==0);CHECK(ScmStringHash("2.10")==0xB14DD2BCU);const char p[]="com.example.app\\0--arg";CHECK(ParseProcessCmdline(p,sizeof(p))=="com.example.app");}
}
int main(){TestHelpers();TestMutex();TestVersion();TestMemory();return 0;}
