LSAF_DIR := .
PROJECTS := samples/button samples/widget samples/login samples/multi_window samples/calculator samples/todo samples/font samples/textedit samples/icon
ANDROID_PROJECTS := samples/login samples/calculator samples/font samples/textedit samples/icon
# The browser backend has one window.
WEB_PROJECTS := $(filter-out samples/multi_window,$(PROJECTS))
# iOS has one window too.
IOS_PROJECTS := $(filter-out samples/multi_window,$(PROJECTS))
include mk/lsaf.mk

ifeq ($(filter android web ios,$(PLATFORM)),)
UCD ?= /usr/share/unicode/ucd
.PHONY: test-textedit test-graphemes
test-graphemes: $(BUILD)/test-graphemes$(EXE) $(RUNTIME)
	$(RUNNER) $< < "$(UCD)/auxiliary/GraphemeBreakTest.txt"

$(BUILD)/test-graphemes$(EXE): tests/graphemes.c src/textedit/grapheme.c src/textedit/grapheme_data.h src/textedit/textedit.h $(CONFIG)
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) $< $(LDLIBS) -o $@

# Host tests for the Android editor. No SDK or device required.
.PHONY: test-android-ime
test-android-ime: $(BUILD)/test-android-ime$(EXE) $(RUNTIME)
	javac -d $(BUILD) platform/android/ImeDeletion.java tests/ImeDeletionTest.java
	java -cp $(BUILD) org.libsdl.app.ImeDeletionTest
	$(RUNNER) $<

$(BUILD)/test-android-ime$(EXE): tests/android_ime.c src/sdl_ime.c $(OBJECTS) $(FONT_OBJECT) $(CONFIG)
	$(CC) $(CPPFLAGS) $(CFLAGS) -UNDEBUG $(LDFLAGS) $< $(filter-out %/sdl_ime.o,$(OBJECTS)) $(FONT_OBJECT) $(LDLIBS) -o $@

.PHONY: test-icons
test-icons: $(BUILD)/test-icons$(EXE) $(RUNTIME)
	$(RUNNER) $< $(EMOJI)
$(BUILD)/test-icons$(EXE): tests/icons.c samples/icon/src/icons.inc

.PHONY: test-sidebar
test-sidebar: $(BUILD)/test-sidebar$(EXE) $(RUNTIME)
	$(RUNNER) $<
$(BUILD)/test-sidebar$(EXE): tests/sidebar.c

.PHONY: test-render
test-render: $(BUILD)/test-render$(EXE) $(RUNTIME)
	$(RUNNER) $<
.PHONY: test-render-golden update-golden
test-render-golden: $(BUILD)/test-render$(EXE) $(RUNTIME)
	@mkdir -p $(BUILD)/render-diffs
	$(RUNNER) $< --golden $(BUILD)/render-diffs

update-golden: $(BUILD)/test-render$(EXE) $(RUNTIME)
	@mkdir -p tests/golden/software
	$(RUNNER) $< --update-golden

$(BUILD)/test-render$(EXE): tests/render.c tests/golden.c tests/golden.h $(OBJECTS) $(FONT_OBJECT) $(CONFIG)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) tests/render.c tests/golden.c $(OBJECTS) $(FONT_OBJECT) $(LDLIBS) -o $@

.PHONY: bench-render
bench-render: $(BUILD)/bench-render$(EXE) $(RUNTIME)
$(BUILD)/bench-render$(EXE): tests/bench_render.c

.PHONY: bench-textedit
test-textedit: $(BUILD)/test-textedit$(EXE) $(RUNTIME)
bench-textedit: $(BUILD)/bench-textedit$(EXE) $(RUNTIME)
test-textedit bench-textedit:
	$(RUNNER) $<

$(BUILD)/test-textedit$(EXE): tests/textedit.c
$(BUILD)/bench-textedit$(EXE): tests/bench_textedit.c
$(BUILD)/test-icons$(EXE) $(BUILD)/test-sidebar$(EXE) $(BUILD)/test-textedit$(EXE) $(BUILD)/bench-textedit$(EXE) $(BUILD)/bench-render$(EXE): $(OBJECTS) $(FONT_OBJECT) $(CONFIG)
	$(CC) $(CPPFLAGS) $(CFLAGS) -UNDEBUG $(LDFLAGS) $(filter %.c,$^) $(OBJECTS) $(FONT_OBJECT) $(LDLIBS) -o $@
endif
