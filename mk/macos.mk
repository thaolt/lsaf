CC := clang
BUILD := build/macos$(RENDERER_SUFFIX)
LDFLAGS += -Wl,-dead_strip
