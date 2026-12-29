include $(LSAF_ROOT)/mk/fonts.mk
include $(LSAF_ROOT)/mk/sources.mk
BIN ?= $(BUILD)
PKG_CONFIG ?= pkg-config
SDL_CFLAGS := $(shell $(PKG_CONFIG) --cflags sdl3)
SDL_LIBS ?= $(shell $(PKG_CONFIG) --libs sdl3)
CPPFLAGS += $(LSAF_FONT_FLAGS) -DLV_CONF_SKIP -DLV_FONT_MONTSERRAT_32=1 -I$(LSAF_ROOT)/include -I$(LSAF_ROOT)/lvgl/include $(SDL_CFLAGS)
LDLIBS += $(SDL_LIBS) -lm

CONFIG := $(MAKEFILE_LIST)
SOURCES := $(LSAF_C_SOURCES) $(shell find $(LSAF_ROOT)/lvgl/src -name '*.c')
OBJECTS := $(patsubst $(LSAF_ROOT)/%.c,$(BUILD)/framework/%.o,$(SOURCES))
APP_OBJECTS := $(patsubst %.c,$(BUILD)/app/%.o,$(foreach app,$(APPS),$($(app)_SOURCES)))

# Keep the recipe on the pattern rules so that $< is always the C source,
# whatever order the generated dependency files list their prerequisites.
define compile
@mkdir -p $(@D)
$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@
endef
$(OBJECTS): $(BUILD)/framework/%.o: $(LSAF_ROOT)/%.c $(CONFIG)
	$(compile)
$(APP_OBJECTS): $(BUILD)/app/%.o: %.c $(CONFIG)
	$(compile)

FONT_OBJECT := $(BUILD)/framework/src/font_data.o
$(FONT_OBJECT): $(LSAF_ROOT)/src/font_data.S $(LSAF_FONT_FILES) $(FONT_MODE) $(CONFIG)
	@mkdir -p $(@D)
	$(CC) $(LSAF_FONT_ASFLAGS) -c $< -o $@

RUN_APP ?= $(RUNNER) ./$(BIN)/$(1)$(EXE)

define application
$(1): $(BIN)/$(1)$(EXE) $(RUNTIME)
ifeq ($(PLATFORM),web)
$(BIN)/$(1)$(EXE): $(LINK_DEPS) $(BUILD)/$(1).app.js
$(BIN)/$(1)$(EXE): LDFLAGS += --pre-js $(BUILD)/$(1).app.js
$(BUILD)/$(1).app.js: $(CONFIG)
	@mkdir -p $$(@D)
	echo "Module['lsafStorage'] = '$(1)';" > $$@
endif
$(BIN)/$(1)$(EXE): $(patsubst %.c,$(BUILD)/app/%.o,$($(1)_SOURCES)) $(OBJECTS) $(FONT_OBJECT)
	@mkdir -p $$(@D)
	$$(CC) $$(LDFLAGS) $$(filter-out $$(LINK_DEPS) %.app.js,$$^) $$(LDLIBS) -o $$@
.PHONY: run-$(1)
run-$(1): $(1)
	$(RUN_APP)
endef
$(foreach app,$(APPS),$(eval $(call application,$(app))))

-include $(OBJECTS:.o=.d) $(APP_OBJECTS:.o=.d)
clean:
	rm -rf $(BUILD) $(CLEAN_BINS)
