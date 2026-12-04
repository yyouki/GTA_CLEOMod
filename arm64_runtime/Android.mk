LOCAL_PATH := $(call my-dir)
ROOT_PATH := $(LOCAL_PATH)/..
AML_ROOT := $(firstword $(wildcard $(ROOT_PATH)/AML_src/AndroidModLoader-*))
PSDK_ROOT := $(firstword $(wildcard $(ROOT_PATH)/PSDK_src/aml-psdk-*))

ifeq ($(strip $(AML_ROOT)),)
    $(error AndroidModLoader source archive is missing; run the pinned dependency setup first)
endif
ifeq ($(strip $(PSDK_ROOT)),)
    $(error AML PSDK source archive is missing; run the pinned dependency setup first)
endif

include $(CLEAR_VARS)
LOCAL_CPP_EXTENSION := .cpp .cc
LOCAL_MODULE := CLEOMod64
LOCAL_SRC_FILES := \
    main.cpp \
    ../runtime/arm64/aapcs64_argument_marshalling.cpp \
    ../runtime/arm64/typed_call_aarch64.cpp \
    typed_call_aarch64_bridge.S \
    ../runtime/arm64/gtasa210_psdk_script_access.cpp \
    ../runtime/arm64/gtasa210_external_script_regions.cpp \
    ../runtime/arm64/gtasa210_process_one_command_hook.cpp \
    ../runtime/arm64/gtasa210_legacy_native_opcode_dispatcher.cpp \
    ../runtime/arm64/gtasa210_cleo_script_loader.cpp \
    ../runtime/arm64/gtasa210_game_build_id.cpp \
    ../runtime/arm64/gtasa210_script_lifecycle_hooks.cpp \
    ../runtime/arm64/opcode0dd2_adapter.cpp \
    ../runtime/arm64/call_context_aarch64.cpp \
    ../runtime/arm64/call_context_aarch64_bridge.S \
    ../runtime/cleo_vm/bytecode_cursor.cpp \
    ../runtime/cleo_vm/scm_bytecode_view.cpp \
    ../runtime/cleo_vm/scm_parameter_decoder.cpp \
    ../runtime/cleo_vm/native_call_signature.cpp \
    ../runtime/cleo_vm/native_call_marshalling.cpp \
    ../runtime/cleo_vm/native_call_script_adapter.cpp \
    ../runtime/cleo_vm/native_call_execution.cpp \
    ../runtime/cleo_vm/native_call_script_execution.cpp \
    ../runtime/cleo_vm/native_call_host_adapter.cpp \
    ../runtime/cleo_vm/utility_opcode_execution.cpp \
    ../runtime/cleo_vm/scm_mutex_variable_store.cpp \
    ../runtime/scm_native_handle_table.cpp \
    ../runtime/scm_native_handle_registry.cpp \
    ../runtime/scm_virtual_address_space.cpp

LOCAL_C_INCLUDES += \
    $(ROOT_PATH) \
    $(ROOT_PATH)/mod \
    $(AML_ROOT) \
    $(AML_ROOT)/include \
    $(PSDK_ROOT)

LOCAL_CFLAGS += -O2 -DNDEBUG -std=c11
LOCAL_CPPFLAGS += -O2 -DNDEBUG -std=c++17 -fexceptions -frtti
LOCAL_LDLIBS += -llog -ldl

include $(BUILD_SHARED_LIBRARY)
