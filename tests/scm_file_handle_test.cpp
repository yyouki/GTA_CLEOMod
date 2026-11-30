#include "../runtime/scm_native_handle_registry.h"

#include <cassert>
#include <cstdint>
#include <cstdio>

int main() {
    FILE* first_file = std::tmpfile();
    assert(first_file != nullptr);

    int32_t first_token = 0;
    assert(cleomod::abi::StoreScmFileHandle(first_file, first_token));
    assert(first_token > 0);
    assert(cleomod::abi::ResolveScmFileHandle(first_token) == first_file);
    uintptr_t resolved_pointer = 0;
    assert(cleomod::abi::ResolveScmNativeHandleAny(first_token,
                                                    resolved_pointer));
    assert(resolved_pointer == reinterpret_cast<uintptr_t>(first_file));

    // Take consumes the token, but leaves native FILE ownership with the caller.
    FILE* taken_file = cleomod::abi::TakeScmFileHandle(first_token);
    assert(taken_file == first_file);
    assert(cleomod::abi::ResolveScmFileHandle(first_token) == nullptr);
    assert(std::fclose(taken_file) == 0);

    FILE* second_file = std::tmpfile();
    assert(second_file != nullptr);
    int32_t second_token = 0;
    assert(cleomod::abi::StoreScmFileHandle(second_file, second_token));
    assert(second_token != first_token);  // Slot generation rejects stale tokens.
    assert(cleomod::abi::ResolveScmFileHandle(first_token) == nullptr);
    assert(cleomod::abi::ResolveScmFileHandle(second_token) == second_file);

    assert(cleomod::abi::TakeScmFileHandle(second_token) == second_file);
    assert(cleomod::abi::ResolveScmFileHandle(second_token) == nullptr);
    assert(std::fclose(second_file) == 0);

    int32_t null_token = 123;
    assert(!cleomod::abi::StoreScmFileHandle(nullptr, null_token));
    assert(null_token == 0);

    // Library and function pointers use separate token kinds as well.
    int library_marker = 0;
    int function_marker = 0;
    int32_t library_token = 0;
    int32_t function_token = 0;
    assert(cleomod::abi::StoreScmNativeHandle(
        cleomod::abi::NativeHandleKind::kDynamicLibrary,
        &library_marker, library_token));
    assert(cleomod::abi::StoreScmNativeHandle(
        cleomod::abi::NativeHandleKind::kFunction,
        &function_marker, function_token));

    assert(cleomod::abi::ResolveScmNativeHandle(
               cleomod::abi::NativeHandleKind::kDynamicLibrary,
               library_token) == &library_marker);
    assert(cleomod::abi::ResolveScmNativeHandle(
               cleomod::abi::NativeHandleKind::kFunction,
               function_token) == &function_marker);
    assert(cleomod::abi::ResolveScmNativeHandle(
               cleomod::abi::NativeHandleKind::kFunction,
               library_token) == nullptr);
    assert(cleomod::abi::ResolveScmNativeHandleAny(
        function_token, resolved_pointer));
    assert(resolved_pointer == reinterpret_cast<uintptr_t>(&function_marker));

    assert(cleomod::abi::TakeScmNativeHandle(
               cleomod::abi::NativeHandleKind::kFunction,
               function_token) == &function_marker);
    assert(cleomod::abi::ResolveScmNativeHandleAny(
        function_token, resolved_pointer) == false);
    assert(cleomod::abi::TakeScmNativeHandle(
               cleomod::abi::NativeHandleKind::kDynamicLibrary,
               library_token) == &library_marker);
    return 0;
}
