#pragma once

#include "scm_native_handle_table.h"

namespace cleo {
namespace abi {

// Shared process-wide registry used by the CLEOMod opcode handlers.
ScmNativeHandleTable& NativeHandles();

}  // namespace abi
}  // namespace cleo
