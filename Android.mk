LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_CPP_EXTENSION := .cpp .cc
LOCAL_MODULE := CLEOMod
LOCAL_SRC_FILES := main.cpp mod/logger.cpp mod/config.cpp libcleo.cpp cleo201_refactor.cpp cleo4opcodes.cpp cleo5opcodes.cpp cleomath.cpp runtime/scm_native_handle_table.cpp runtime/scm_native_handle_registry.cpp runtime/scm_virtual_address_space.cpp mini-scanf-cleo/c_scan.c

LOCAL_CFLAGS += -O2 -DNDEBUG -DAML_CLEO -std=c11
LOCAL_CXXFLAGS += -O2 -DNDEBUG -DAML_CLEO -std=c++17

# Keep the existing runtime on ARM32 until an AArch64 libcleo and hook backend exist.
ifeq ($(TARGET_ARCH_ABI),armeabi-v7a)
    LOCAL_CFLAGS += -mfloat-abi=softfp
    LOCAL_CXXFLAGS += -mfloat-abi=softfp
else ifeq ($(TARGET_ARCH_ABI),arm64-v8a)
    $(error ARM64 is not ready: libcleo.cpp embeds an ELF32/ARM runtime and main.cpp contains ARM32-only hooks)
else
    $(error Unsupported Android ABI: $(TARGET_ARCH_ABI))
endif

LOCAL_LDLIBS += -llog
include $(BUILD_SHARED_LIBRARY)
