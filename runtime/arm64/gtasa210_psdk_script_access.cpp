#include "gtasa210_psdk_script_access.h"
#include "gtasa210_external_script_regions.h"

#include <aml-psdk/game_sa/engine/TheScripts.h>
#include <aml-psdk/game_sa/engine/StreamedScripts.h>

namespace cleomod {
namespace arm64 {
namespace gtasa210 {

cleo_arm64_data_v1* ReadParam(void* context, void* script_handle) noexcept {
    (void)context;
    if (script_handle == nullptr) {
        return nullptr;
    }

    auto* script = static_cast<CRunningScript*>(script_handle);
    script->CollectParameters(1);
    return reinterpret_cast<cleo_arm64_data_v1*>(&ScriptParams[0]);
}

cleo_arm64_data_v1* GetScriptVariable(
    void* context, void* script_handle) noexcept {
    (void)context;
    if (script_handle == nullptr) {
        return nullptr;
    }

    auto* script = static_cast<CRunningScript*>(script_handle);
    tScriptParam* variable = script->GetPointerToScriptVariable(0);
    return reinterpret_cast<cleo_arm64_data_v1*>(variable);
}

scm_vm::ScmBytecodeViewStatus ResolveScriptBytecodeView(
    CRunningScript* script, scm_vm::ScmBytecodeView* view) noexcept {
    if (script == nullptr || view == nullptr ||
        script->m_pBaseIP == nullptr || script->m_pCurrentIP == nullptr) {
        return scm_vm::ScmBytecodeViewStatus::kInvalidInput;
    }

    // Main script and streamed script buffers are the only regions accepted
    // here. Arbitrary script pointers must be registered by a future loader.
    scm_vm::ScmBytecodeRegion regions[
        83U + kMaxExternalScriptBytecodeRegions] = {};
    size_t region_count = 0U;

    const uint8_t* script_space =
        CTheScripts::ValueProxy_ScriptSpace::Get();
    const uint32_t main_script_size =
        CTheScripts::ValueProxy_MainScriptSize::Get();
    if (script_space != nullptr && main_script_size != 0U) {
        regions[region_count++] = {
            script_space, static_cast<size_t>(main_script_size)
        };
    }

    CStreamedScripts& streamed_scripts =
        CTheScripts::ValueProxy_StreamedScripts::Get();
    const uint16_t streamed_count =
        streamed_scripts.GetNumberOfStreamedScripts();
    if (streamed_count > 82U) {
        return scm_vm::ScmBytecodeViewStatus::kInvalidRegion;
    }

    for (uint16_t index = 0U; index < streamed_count; ++index) {
        const tStreamedScript& streamed =
            streamed_scripts.m_aScripts[index];
        if (streamed.data == nullptr || streamed.m_nsize <= 0) {
            continue;
        }

        bool duplicate = false;
        for (size_t existing = 0U; existing < region_count; ++existing) {
            if (regions[existing].begin == streamed.data &&
                regions[existing].size ==
                    static_cast<size_t>(streamed.m_nsize)) {
                duplicate = true;
                break;
            }
        }
        if (!duplicate) {
            if (region_count >= 83U) {
                return scm_vm::ScmBytecodeViewStatus::kInvalidRegion;
            }
            regions[region_count++] = {
                streamed.data, static_cast<size_t>(streamed.m_nsize)
            };
        }
    }

    scm_vm::ScmBytecodeRegion external_regions[
        kMaxExternalScriptBytecodeRegions] = {};
    const size_t external_count = CopyExternalScriptBytecodeRegions(
        external_regions, kMaxExternalScriptBytecodeRegions);
    for (size_t index = 0U; index < external_count; ++index) {
        const scm_vm::ScmBytecodeRegion& candidate = external_regions[index];
        bool duplicate = false;
        const uintptr_t candidate_begin =
            reinterpret_cast<uintptr_t>(candidate.begin);
        if (candidate.begin == nullptr || candidate.size == 0U ||
            candidate.size > UINTPTR_MAX - candidate_begin) {
            return scm_vm::ScmBytecodeViewStatus::kInvalidRegion;
        }
        const uintptr_t candidate_end = candidate_begin + candidate.size;

        for (size_t existing = 0U; existing < region_count; ++existing) {
            const uintptr_t existing_begin =
                reinterpret_cast<uintptr_t>(regions[existing].begin);
            if (regions[existing].size >
                UINTPTR_MAX - existing_begin) {
                return scm_vm::ScmBytecodeViewStatus::kInvalidRegion;
            }
            const uintptr_t existing_end =
                existing_begin + regions[existing].size;
            if (candidate.begin == regions[existing].begin &&
                candidate.size == regions[existing].size) {
                duplicate = true;
                break;
            }
            if (candidate_begin < existing_end &&
                existing_begin < candidate_end) {
                return scm_vm::ScmBytecodeViewStatus::kInvalidRegion;
            }
        }

        if (!duplicate) {
            if (region_count >=
                83U + kMaxExternalScriptBytecodeRegions) {
                return scm_vm::ScmBytecodeViewStatus::kInvalidRegion;
            }
            regions[region_count++] = candidate;
        }
    }

    return scm_vm::ResolveScmBytecodeView(
        script->m_pBaseIP, script->m_pCurrentIP,
        regions, region_count, view);
}

int32_t ReadInstructionPointer(
    void* context, void* script_handle, uint32_t* instruction_pointer) noexcept {
    if (context == nullptr || script_handle == nullptr ||
        instruction_pointer == nullptr) {
        return 1;
    }
    const auto* cursor = static_cast<const ScriptCursorContext*>(context);
    auto* script = static_cast<CRunningScript*>(script_handle);
    if (cursor->bytecode_begin == nullptr ||
        script->m_pBaseIP != cursor->bytecode_begin) {
        return 1;
    }

    const scm_vm::ScmBytecodeRegion region = {
        cursor->bytecode_begin, cursor->bytecode_size
    };
    scm_vm::ScmBytecodeView view;
    if (scm_vm::ResolveScmBytecodeView(
            cursor->bytecode_begin, script->m_pCurrentIP,
            &region, 1U, &view) != scm_vm::ScmBytecodeViewStatus::kOk) {
        return 1;
    }
    *instruction_pointer = view.instruction_pointer;
    return 0;
}

int32_t WriteInstructionPointer(
    void* context, void* script_handle, uint32_t instruction_pointer) noexcept {
    if (context == nullptr || script_handle == nullptr) {
        return 1;
    }
    const auto* cursor = static_cast<const ScriptCursorContext*>(context);
    auto* script = static_cast<CRunningScript*>(script_handle);
    if (cursor->bytecode_begin == nullptr ||
        script->m_pBaseIP != cursor->bytecode_begin ||
        instruction_pointer > cursor->bytecode_size) {
        return 1;
    }

    script->m_pCurrentIP = const_cast<unsigned char*>(
        cursor->bytecode_begin + instruction_pointer);
    return 0;
}

void InitializeScriptCursorAccess(
    const scm_vm::ScmBytecodeView& view,
    ScriptCursorContext* context,
    scm_vm::NativeCallHostCursorAccess* cursor_access) noexcept {
    if (context == nullptr || cursor_access == nullptr ||
        view.begin == nullptr) {
        return;
    }
    context->bytecode_begin = view.begin;
    context->bytecode_size = view.size;
    cursor_access->read_instruction_pointer = &ReadInstructionPointer;
    cursor_access->write_instruction_pointer = &WriteInstructionPointer;
    cursor_access->context = context;
}

}  // namespace gtasa210
}  // namespace arm64
}  // namespace cleomod

extern "C" cleo_arm64_data_v1* cleomod_gtasa210_psdk_read_param(
    void* context, void* script_handle) noexcept {
    return cleomod::arm64::gtasa210::ReadParam(context, script_handle);
}

extern "C" cleo_arm64_data_v1* cleomod_gtasa210_psdk_get_script_variable(
    void* context, void* script_handle) noexcept {
    return cleomod::arm64::gtasa210::GetScriptVariable(
        context, script_handle);
}
