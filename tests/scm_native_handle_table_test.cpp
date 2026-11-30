#include "../runtime/scm_native_handle_table.h"

#include <cassert>
#include <cstdint>
#include <limits>

using cleomod::abi::NativeHandleKind;
using cleomod::abi::ScmNativeHandleTable;

int main() {
    ScmNativeHandleTable table;
    int32_t file_handle = 0;
    uintptr_t native_value = 0;

    // Native addresses may exceed 32 bits even though the SCM token cannot.
    const uintptr_t native_file = static_cast<uintptr_t>(0x123456789ABCULL);
    assert(table.Insert(NativeHandleKind::kFile, native_file, file_handle));
    assert(file_handle > 0);
    assert(table.ActiveCount() == 1);

    assert(table.Resolve(file_handle, NativeHandleKind::kFile, native_value));
    assert(native_value == native_file);

    // A token cannot be resolved through a different resource type.
    assert(!table.Resolve(file_handle, NativeHandleKind::kDynamicLibrary,
                          native_value));

    // Erase invalidates the old token and returns the full-width native value.
    assert(table.Erase(file_handle, NativeHandleKind::kFile, &native_value));
    assert(native_value == native_file);
    assert(table.ActiveCount() == 0);
    assert(!table.Resolve(file_handle, NativeHandleKind::kFile, native_value));
    assert(!table.Erase(file_handle, NativeHandleKind::kFile));

    int32_t replacement_handle = 0;
    const uintptr_t replacement_native = static_cast<uintptr_t>(0x76543210FEDCULL);
    assert(table.Insert(NativeHandleKind::kFile, replacement_native,
                        replacement_handle));
    assert(replacement_handle != file_handle);  // Generation prevents stale reuse.
    assert(table.Resolve(replacement_handle, NativeHandleKind::kFile,
                         native_value));
    assert(native_value == replacement_native);

    // Zero, negative SCM values and invalid kinds are never valid handles.
    assert(!table.Insert(NativeHandleKind::kFile, 0, file_handle));
    assert(!table.Resolve(0, NativeHandleKind::kFile, native_value));
    assert(!table.Resolve(-1, NativeHandleKind::kFile, native_value));
    assert(!table.Insert(NativeHandleKind::kInvalid, 1, file_handle));
    assert(!table.Insert(NativeHandleKind::kReserved, 1, file_handle));
    assert(!table.Resolve(replacement_handle, NativeHandleKind::kInvalid,
                          native_value));

    assert(table.Erase(replacement_handle, NativeHandleKind::kFile));
    assert(table.ActiveCount() == 0);

    // Resetting one resource kind must not invalidate unrelated handles.
    int32_t file_to_invalidate = 0;
    int32_t library_to_keep = 0;
    assert(table.Insert(NativeHandleKind::kFile, native_file, file_to_invalidate));
    assert(table.Insert(NativeHandleKind::kDynamicLibrary, replacement_native,
                        library_to_keep));
    assert(table.InvalidateKind(NativeHandleKind::kFile) == 1);
    assert(!table.Resolve(file_to_invalidate, NativeHandleKind::kFile,
                         native_value));
    assert(table.Resolve(library_to_keep, NativeHandleKind::kDynamicLibrary,
                         native_value));
    assert(native_value == replacement_native);
    assert(table.ActiveCount() == 1);
    assert(table.InvalidateKind(NativeHandleKind::kInvalid) == 0);
    assert(table.Erase(library_to_keep, NativeHandleKind::kDynamicLibrary));
    assert(table.ActiveCount() == 0);
    return 0;
}
