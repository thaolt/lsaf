# Shared by GNU Make desktop builds and ndk-build.
LSAF_FONT_FLAGS := -DLV_USE_TINY_TTF=1 -DLV_USE_STDLIB_MALLOC=LV_STDLIB_CLIB
LSAF_FONT_ASFLAGS := -DLSAF_FONTS=$(LSAF_ROOT)/assets/fonts
ifeq ($(EMOJI),none)
LSAF_FONT_ASFLAGS += -DLSAF_NO_EMOJI
else ifeq ($(EMOJI),color)
LSAF_FONT_ASFLAGS += -DLSAF_COLOR_EMOJI
endif
LSAF_FONT_FILES := $(wildcard $(LSAF_ROOT)/assets/fonts/*.ttf) $(wildcard $(LSAF_ROOT)/assets/fonts/*.txt)
