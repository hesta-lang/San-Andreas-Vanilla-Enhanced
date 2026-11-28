LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)

LOCAL_MODULE := SAVE
LOCAL_CPP_EXTENSION := .cpp
LOCAL_SRC_FILES := src/main.cpp src/lighting.cpp

LOCAL_C_INCLUDES += $(LOCAL_PATH)/external/aml-psdk
LOCAL_C_INCLUDES += $(LOCAL_PATH)/external/aml-runtime/template_of_mod

LOCAL_CPPFLAGS += -std=c++17 -O2 -DNDEBUG
LOCAL_CFLAGS += -mfloat-abi=softfp
LOCAL_LDLIBS += -llog

include $(BUILD_SHARED_LIBRARY)
