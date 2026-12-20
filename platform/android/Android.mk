LSWF_ROOT := $(abspath $(call my-dir)/../..)
include $(abspath $(call my-dir)/../..)/SDL/Android.mk

LOCAL_PATH := $(LSWF_ROOT)
include $(CLEAR_VARS)
LOCAL_MODULE := lswf
LOCAL_SRC_FILES := src/lswf.c src/lswf_window.c src/sdl_display.c src/sdl_mouse.c \
                   src/sdl_keyboard.c src/sdl_ime.c $(patsubst $(LSWF_ROOT)/%,%,$(shell find $(LSWF_ROOT)/lvgl/src -name '*.c'))
LOCAL_EXPORT_C_INCLUDES := $(LOCAL_PATH)/include $(LOCAL_PATH)/lvgl/include
LOCAL_C_INCLUDES := $(LOCAL_EXPORT_C_INCLUDES)
LOCAL_EXPORT_CFLAGS := -DLV_CONF_SKIP -DLV_FONT_MONTSERRAT_32=1
LOCAL_CFLAGS := $(LOCAL_EXPORT_CFLAGS)
LOCAL_SHARED_LIBRARIES := SDL3
include $(BUILD_STATIC_LIBRARY)

define app_module
LOCAL_PATH := $($(1)_DIR)
include $(CLEAR_VARS)
LOCAL_MODULE := $(1)
LOCAL_CFLAGS := $($(1)_ANDROID_CFLAGS)
LOCAL_SRC_FILES := $($(1)_SOURCES)
LOCAL_STATIC_LIBRARIES := lswf
LOCAL_SHARED_LIBRARIES := SDL3
include $(BUILD_SHARED_LIBRARY)
endef
$(foreach app,$(LSWF_APPS),$(eval $(call app_module,$(app))))
