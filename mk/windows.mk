TARGET := x86_64-w64-mingw32
CC := $(TARGET)-gcc
PKG_CONFIG := $(TARGET)-pkg-config
SDL_LIBS := $(shell $(PKG_CONFIG) --libs-only-l sdl3)
WINE ?= wine
RUNNER := WINEDEBUG=-all $(WINE)
BUILD := build/windows$(RENDERER_SUFFIX)
ifdef PROJECTS
BUILD := build-win32$(RENDERER_SUFFIX)
endif
EXE := .exe
CFLAGS += -ffunction-sections -fdata-sections
LDFLAGS += -Wl,--gc-sections -static-libgcc
SDL_BIN := $(shell $(PKG_CONFIG) --variable=prefix sdl3)/bin
# MinGW can import winpthreads for thread-local storage even with static libgcc.
MINGW_BIN := $(shell $(CC) -print-sysroot)/mingw/bin
WINPTHREAD := $(firstword $(wildcard $(MINGW_BIN)/libwinpthread-1.dll $(SDL_BIN)/libwinpthread-1.dll))
RUNTIME := $(BUILD)/SDL3.dll $(addprefix $(BUILD)/,$(notdir $(WINPTHREAD)))

$(BUILD)/SDL3.dll: $(SDL_BIN)/SDL3.dll
$(BUILD)/libwinpthread-1.dll: $(WINPTHREAD)
$(RUNTIME):
	@mkdir -p $(@D)
	cp $< $@
