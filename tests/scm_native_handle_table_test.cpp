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
    assert(!table.Insert(static_cast<NativeHandleKind>(8), 1, file_handle));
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

    // TakeKind transfers every native resource of one kind to the caller.
    int directory_scan_marker = 0;
    int file_marker = 0;
    int32_t directory_scan_token = 0;
    int32_t file_token = 0;
    assert(table.Insert(NativeHandleKind::kDirectoryScan,
                        reinterpret_cast<uintptr_t>(&directory_scan_marker),
                        directory_scan_token));
    assert(table.Insert(NativeHandleKind::kFile,
                        reinterpret_cast<uintptr_t>(&file_marker), file_token));
    assert(table.ResolveAny(directory_scan_token, native_value));
    assert(native_value == reinterpret_cast<uintptr_t>(&directory_scan_marker));
    assert(table.ResolveAny(file_token, native_value));
    assert(native_value == reinterpret_cast<uintptr_t>(&file_marker));
    const std::vector<uintptr_t> scans =
        table.TakeKind(NativeHandleKind::kDirectoryScan);
    assert(scans.size() == 1);
    assert(scans[0] == reinterpret_cast<uintptr_t>(&directory_scan_marker));
    assert(!table.Resolve(directory_scan_token, NativeHandleKind::kDirectoryScan,
                          native_value));
    assert(!table.ResolveAny(directory_scan_token, native_value));
    assert(table.Resolve(file_token, NativeHandleKind::kFile, native_value));
    assert(native_value == reinterpret_cast<uintptr_t>(&file_marker));
    assert(table.ActiveCount() == 1);
    assert(table.Erase(file_token, NativeHandleKind::kFile));
    assert(table.ActiveCount() == 0);

    // Removing a native script must invalidate every SCM token for that pointer.
    int script_marker = 0;
    int32_t script_token_a = 0;
    int32_t script_token_b = 0;
    const uintptr_t script_pointer = reinterpret_cast<uintptr_t>(&script_marker);
    assert(table.Insert(NativeHandleKind::kScript, script_pointer,
                        script_token_a));
    assert(table.Insert(NativeHandleKind::kScript, script_pointer,
                        script_token_b));
    assert(table.EraseNative(NativeHandleKind::kScript, script_pointer) == 2);
    assert(!table.Resolve(script_token_a, NativeHandleKind::kScript,
                          native_value));
    assert(!table.Resolve(script_token_b, NativeHandleKind::kScript,
                          native_value));
    assert(table.ActiveCount() == 0);

    // Function tokens are tied to their owning dynamic library.
    int library_owner_a = 0;
    int library_owner_b = 0;
    int function_a = 0;
    int function_b = 0;
    int function_from_main = 0;
    int32_t token_a = 0;
    int32_t token_b = 0;
    int32_t main_token = 0;
    assert(table.Insert(NativeHandleKind::kFunction,
                        reinterpret_cast<uintptr_t>(&function_a), token_a,
                        reinterpret_cast<uintptr_t>(&library_owner_a)));
    assert(table.Insert(NativeHandleKind::kFunction,
                        reinterpret_cast<uintptr_t>(&function_b), token_b,
                        reinterpret_cast<uintptr_t>(&library_owner_b)));
    assert(table.Insert(NativeHandleKind::kFunction,
                        reinterpret_cast<uintptr_t>(&function_from_main),
                        main_token));
    assert(table.EraseOwned(
               NativeHandleKind::kFunction,
               reinterpret_cast<uintptr_t>(&library_owner_a)) == 1);
    assert(!table.Resolve(token_a, NativeHandleKind::kFunction, native_value));
    assert(table.Resolve(token_b, NativeHandleKind::kFunction, native_value));
    assert(native_value == reinterpret_cast<uintptr_t>(&function_b));
    assert(table.Resolve(main_token, NativeHandleKind::kFunction, native_value));
    assert(native_value == reinterpret_cast<uintptr_t>(&function_from_main));
    assert(table.Erase(token_b, NativeHandleKind::kFunction));
    assert(table.Erase(main_token, NativeHandleKind::kFunction));
    assert(table.ActiveCount() == 0);
    return 0;
}
