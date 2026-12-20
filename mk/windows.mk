TARGET := x86_64-w64-mingw32
CC := $(TARGET)-gcc
PKG_CONFIG := $(TARGET)-pkg-config
SDL_LIBS := $(shell $(PKG_CONFIG) --libs-only-l sdl3)
WINE ?= wine
RUNNER := WINEDEBUG=-all $(WINE)
BUILD := build/windows
ifdef PROJECTS
BUILD := build-win32
endif
EXE := .exe
CFLAGS += -ffunction-sections -fdata-sections
LDFLAGS += -Wl,--gc-sections -static-libgcc
RUNTIME := $(BUILD)/SDL3.dll

$(RUNTIME): $(shell $(PKG_CONFIG) --variable=prefix sdl3)/bin/SDL3.dll
	@mkdir -p $(@D)
	cp $< $@
