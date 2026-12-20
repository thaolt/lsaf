CC ?= cc
CFLAGS ?= -O2
CFLAGS += -ffunction-sections -fdata-sections
CPPFLAGS += -DLV_CONF_SKIP -DLV_FONT_MONTSERRAT_32=1 -Iinclude -Ilvgl/include $(shell pkg-config --cflags sdl3)
LDLIBS += $(shell pkg-config --libs sdl3) -lm
LDFLAGS += -Wl,--gc-sections

COMMON_SOURCES := src/lswf.c src/lswf_window.c src/sdl_mouse.c src/sdl_keyboard.c src/sdl_ime.c $(shell find lvgl/src -name '*.c')
SOURCES := src/sdl_display.c $(COMMON_SOURCES)
OBJECTS := $(SOURCES:%.c=build/%.o)

sample: build/sample

widget_sample: build/widget_sample

login_sample: build/login_sample

multi_window_sample: build/multi_window_sample

calculator_sample: build/calculator_sample

todo_sample: build/todo_sample

build/sample: build/samples/sample.o $(OBJECTS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/widget_sample: build/samples/widget_sample.o $(OBJECTS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/login_sample: build/samples/login_sample.o $(OBJECTS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/multi_window_sample: build/samples/multi_window_sample.o $(OBJECTS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/calculator_sample: build/samples/calculator_sample.o $(OBJECTS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/todo_sample: build/samples/todo_sample.o $(OBJECTS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

-include $(OBJECTS:.o=.d) build/samples/sample.d build/samples/widget_sample.d build/samples/login_sample.d build/samples/multi_window_sample.d build/samples/calculator_sample.d build/samples/todo_sample.d

.PHONY: sample widget_sample login_sample multi_window_sample calculator_sample todo_sample clean
clean:
	rm -rf build
