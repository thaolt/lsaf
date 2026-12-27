BUILD := build/linux$(RENDERER_SUFFIX)
ifdef PROJECTS
BIN := $(if $(RENDERER_SUFFIX),$(BUILD)/bin,build)
CLEAN_BINS := $(addprefix build/,$(APPS))
endif
CFLAGS += -ffunction-sections -fdata-sections
LDFLAGS += -Wl,--gc-sections
