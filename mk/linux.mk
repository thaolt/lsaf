BUILD := build/linux
ifdef PROJECTS
BIN := build
CLEAN_BINS := $(addprefix build/,$(APPS))
endif
CFLAGS += -ffunction-sections -fdata-sections
LDFLAGS += -Wl,--gc-sections
