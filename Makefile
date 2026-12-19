CC ?= cc
CFLAGS ?= -O2
CPPFLAGS += -DLV_CONF_SKIP -Iinclude -Ilvgl/include $(shell pkg-config --cflags sdl3)
LDLIBS += $(shell pkg-config --libs sdl3) -lm

COMMON_SOURCES := src/lswf.c src/sdl_mouse.c src/sdl_keyboard.c src/sdl_ime.c $(shell find lvgl/src -name '*.c')
SOURCES := src/sdl_display.c $(COMMON_SOURCES)
OBJECTS := $(SOURCES:%.c=build/%.o)
GPU_SOURCES := src/sdl_display_gpu.c $(COMMON_SOURCES)
GPU_OBJECTS := $(GPU_SOURCES:%.c=build/gpu/%.o)
GPU_CPPFLAGS := -DLV_USE_DRAW_NANOVG=1 -DLV_USE_NANOVG=1 -DLV_USE_OPENGLES=1 \
	-DLV_USE_EGL=1 -DLV_USE_MATRIX=1 -DLV_USE_FLOAT=1 \
	-DLV_COLOR_FORMAT_DEFAULT=LV_COLOR_FORMAT_XRGB8888 \
	-DLV_USE_STDLIB_MALLOC=LV_STDLIB_CLIB

sample: build/sample

widget_sample: build/widget_sample

login_sample: build/login_sample

widget_sample_gpu: build/widget_sample_gpu

login_sample_gpu: build/login_sample_gpu

sdl_display_gpu: widget_sample_gpu

build/sample: build/samples/sample.o $(OBJECTS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/widget_sample: build/samples/widget_sample.o $(OBJECTS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/login_sample: build/samples/login_sample.o $(OBJECTS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/widget_sample_gpu: build/gpu/samples/widget_sample.o $(GPU_OBJECTS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -ldl -o $@

build/login_sample_gpu: build/gpu/samples/login_sample.o $(GPU_OBJECTS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -ldl -o $@

build/gpu/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(GPU_CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

build/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

-include $(OBJECTS:.o=.d) build/samples/sample.d build/samples/widget_sample.d build/samples/login_sample.d $(GPU_OBJECTS:.o=.d) build/gpu/samples/widget_sample.d build/gpu/samples/login_sample.d

.PHONY: sample widget_sample login_sample widget_sample_gpu login_sample_gpu sdl_display_gpu clean
clean:
	rm -rf build
