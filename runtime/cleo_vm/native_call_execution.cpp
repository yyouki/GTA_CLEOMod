#include "native_call_execution.h"

#include "../arm64/aapcs64_argument_marshalling.h"

namespace cleomod {
namespace scm_vm {

NativeCallExecutionStatus ExecuteLegacyNativeCall(
    const cleo_arm64_host_api_v1* host_api,
    uintptr_t function_address,
    const NativeCallPlan& plan,
    NativeResultWritebackCallback writeback,
    void* writeback_context) {
    if (host_api == nullptr || host_api->call_native == nullptr) {
        return NativeCallExecutionStatus::kInvalidInput;
    }
    if (function_address == 0U) {
        return NativeCallExecutionStatus::kInvalidFunction;
    }
    if (plan.arguments.size() > arm64::kAapcs64MaximumArgumentCount) {
        return NativeCallExecutionStatus::kInvalidPlan;
    }

    for (const cleo_arm64_native_argument_v1& argument : plan.arguments) {
        if (argument.reserved != 0U) {
            return NativeCallExecutionStatus::kInvalidPlan;
        }
        switch (argument.kind) {
            case CLEO_ARM64_ARGUMENT_I32:
            case CLEO_ARM64_ARGUMENT_F32:
                break;
            case CLEO_ARM64_ARGUMENT_POINTER:
                if (argument.value.pointer == 0U) {
                    return NativeCallExecutionStatus::kInvalidPlan;
                }
                break;
            default:
                return NativeCallExecutionStatus::kInvalidPlan;
        }
    }

    cleo_arm64_native_result_v1 native_result = {};
    cleo_arm64_native_result_v1* native_result_pointer = nullptr;
    if (plan.has_result_destination) {
        if (plan.result_destination == 0U ||
            plan.result.reserved != 0U ||
            (plan.result.kind != CLEO_ARM64_ARGUMENT_I32 &&
             plan.result.kind != CLEO_ARM64_ARGUMENT_F32) ||
            writeback == nullptr) {
            return NativeCallExecutionStatus::kInvalidPlan;
        }
        native_result.kind = plan.result.kind;
        native_result_pointer = &native_result;
    } else if (plan.result_destination != 0U ||
               plan.result.kind != 0U ||
               plan.result.reserved != 0U) {
        return NativeCallExecutionStatus::kInvalidPlan;
    }

    const int32_t call_status = host_api->call_native(
        host_api->context,
        function_address,
        plan.arguments.empty() ? nullptr : plan.arguments.data(),
        static_cast<uint32_t>(plan.arguments.size()),
        native_result_pointer);
    if (call_status != 0) {
        return NativeCallExecutionStatus::kNativeCallFailed;
    }

    if (!plan.has_result_destination) {
        return NativeCallExecutionStatus::kOk;
    }

    if (writeback(writeback_context, plan.result_destination,
                  native_result.kind, &native_result.value) != 0) {
        return NativeCallExecutionStatus::kResultWritebackFailed;
    }

    return NativeCallExecutionStatus::kOk;
}

}  // namespace scm_vm
}  // namespace cleomod
