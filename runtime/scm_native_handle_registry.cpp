#include "scm_native_handle_registry.h"

namespace cleo {
namespace abi {

ScmNativeHandleTable& NativeHandles() {
    static ScmNativeHandleTable handles;
    return handles;
}

}  // namespace abi
}  // namespace cleo
