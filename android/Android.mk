LSWF_ROOT := $(call my-dir)/..
include $(call my-dir)/../SDL/Android.mk

LOCAL_PATH := $(LSWF_ROOT)
include $(CLEAR_VARS)
LOCAL_MODULE := lswf
LOCAL_SRC_FILES := src/lswf.c src/lswf_window.c src/sdl_display.c src/sdl_mouse.c \
                   src/sdl_keyboard.c src/sdl_ime.c $(shell find lvgl/src -name '*.c')
LOCAL_EXPORT_C_INCLUDES := $(LOCAL_PATH)/include $(LOCAL_PATH)/lvgl/include
LOCAL_C_INCLUDES := $(LOCAL_EXPORT_C_INCLUDES)
LOCAL_EXPORT_CFLAGS := -DLV_CONF_SKIP -DLV_FONT_MONTSERRAT_32=1
LOCAL_CFLAGS := $(LOCAL_EXPORT_CFLAGS)
LOCAL_SHARED_LIBRARIES := SDL3
include $(BUILD_STATIC_LIBRARY)

include $(CLEAR_VARS)
LOCAL_MODULE := login_sample
LOCAL_CFLAGS := -DLOGIN_PORTRAIT
LOCAL_SRC_FILES := samples/login_sample.c
LOCAL_STATIC_LIBRARIES := lswf
LOCAL_SHARED_LIBRARIES := SDL3
include $(BUILD_SHARED_LIBRARY)

include $(CLEAR_VARS)
LOCAL_MODULE := calculator_sample
LOCAL_SRC_FILES := samples/calculator_sample.c
LOCAL_STATIC_LIBRARIES := lswf
LOCAL_SHARED_LIBRARIES := SDL3
include $(BUILD_SHARED_LIBRARY)
