LSAF_ROOT := $(abspath $(call my-dir)/../..)
include $(abspath $(call my-dir)/../..)/SDL/Android.mk

include $(LSAF_ROOT)/mk/fonts.mk
LOCAL_PATH := $(LSAF_ROOT)
include $(CLEAR_VARS)
LOCAL_MODULE := lsaf
include $(LSAF_ROOT)/mk/sources.mk
LOCAL_SRC_FILES := src/font_data.S $(patsubst $(LSAF_ROOT)/%,%,$(LSAF_C_SOURCES)) \
                   $(patsubst $(LSAF_ROOT)/%,%,$(shell find $(LSAF_ROOT)/lvgl/src -name '*.c'))
LOCAL_EXPORT_C_INCLUDES := $(LOCAL_PATH)/include $(LOCAL_PATH)/lvgl/include
LOCAL_C_INCLUDES := $(LOCAL_EXPORT_C_INCLUDES)
LOCAL_ASFLAGS := $(LSAF_FONT_ASFLAGS)
LOCAL_EXPORT_CFLAGS := $(LSAF_FONT_FLAGS) -DLV_CONF_SKIP -DLV_FONT_MONTSERRAT_32=1
ifeq ($(RENDERER),sdl3)
LOCAL_C_INCLUDES += $(LOCAL_PATH)/lvgl
LOCAL_EXPORT_CFLAGS += -DLSAF_RENDERER_SDL3 -DLV_USE_DRAW_COUNTERS=1
endif
LOCAL_CFLAGS := $(LOCAL_EXPORT_CFLAGS)
LOCAL_SHARED_LIBRARIES := SDL3
# ndk-build does not track flag changes or the assembler's embedded files.
$(addprefix $(TARGET_OBJS)/lsaf/,$(patsubst %.c,%.o,$(filter %.c,$(LOCAL_SRC_FILES)))): $(LSAF_ROOT)/mk/fonts.mk
$(TARGET_OBJS)/lsaf/src/font_data.o: $(LSAF_FONT_FILES)
include $(BUILD_STATIC_LIBRARY)

define app_module
LOCAL_PATH := $($(1)_DIR)
include $(CLEAR_VARS)
LOCAL_MODULE := $(1)
LOCAL_CFLAGS := $($(1)_ANDROID_CFLAGS)
LOCAL_SRC_FILES := $($(1)_SOURCES)
LOCAL_STATIC_LIBRARIES := lsaf
LOCAL_SHARED_LIBRARIES := SDL3
include $(BUILD_SHARED_LIBRARY)
endef
$(foreach app,$(LSAF_APPS),$(eval $(call app_module,$(app))))
