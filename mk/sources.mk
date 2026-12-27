# Shared by desktop GNU Make and Android ndk-build.
LSAF_C_SOURCES := $(wildcard $(LSAF_ROOT)/src/*.c $(LSAF_ROOT)/src/textedit/*.c)
ifeq ($(RENDERER),sdl3)
LSAF_C_SOURCES += $(wildcard $(LSAF_ROOT)/src/draw_sdl3/*.c)
endif
