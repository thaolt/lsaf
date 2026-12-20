BIN ?= $(BUILD)
PKG_CONFIG ?= pkg-config
SDL_CFLAGS := $(shell $(PKG_CONFIG) --cflags sdl3)
SDL_LIBS ?= $(shell $(PKG_CONFIG) --libs sdl3)
CPPFLAGS += -DLV_CONF_SKIP -DLV_FONT_MONTSERRAT_32=1 -I$(LSWF_ROOT)/include -I$(LSWF_ROOT)/lvgl/include $(SDL_CFLAGS)
LDLIBS += $(SDL_LIBS) -lm

CONFIG := $(MAKEFILE_LIST)
SOURCES := $(wildcard $(LSWF_ROOT)/src/*.c) $(shell find $(LSWF_ROOT)/lvgl/src -name '*.c')
OBJECTS := $(patsubst $(LSWF_ROOT)/%.c,$(BUILD)/framework/%.o,$(SOURCES))
APP_OBJECTS := $(patsubst %.c,$(BUILD)/app/%.o,$(foreach app,$(APPS),$($(app)_SOURCES)))

$(OBJECTS): $(BUILD)/framework/%.o: $(LSWF_ROOT)/%.c $(CONFIG)
$(APP_OBJECTS): $(BUILD)/app/%.o: %.c $(CONFIG)
$(OBJECTS) $(APP_OBJECTS):
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

define application
$(1): $(BIN)/$(1)$(EXE) $(RUNTIME)
$(BIN)/$(1)$(EXE): $(patsubst %.c,$(BUILD)/app/%.o,$($(1)_SOURCES)) $(OBJECTS)
	$$(CC) $$(LDFLAGS) $$^ $$(LDLIBS) -o $$@
.PHONY: run-$(1)
run-$(1): $(1)
	$(RUNNER) ./$(BIN)/$(1)$(EXE)
endef
$(foreach app,$(APPS),$(eval $(call application,$(app))))

-include $(OBJECTS:.o=.d) $(APP_OBJECTS:.o=.d)
clean:
	rm -rf $(BUILD) $(CLEAN_BINS)
