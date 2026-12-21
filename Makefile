LSAF_DIR := .
PROJECTS := samples/button samples/widget samples/login samples/multi_window samples/calculator samples/todo samples/font samples/textedit
ANDROID_PROJECTS := samples/login samples/calculator samples/font samples/textedit
include mk/lsaf.mk

ifeq ($(PLATFORM),linux)
UCD ?= /usr/share/unicode/ucd
.PHONY: test-textedit test-graphemes
test-graphemes: $(BUILD)/test-graphemes
	$< < "$(UCD)/auxiliary/GraphemeBreakTest.txt"

$(BUILD)/test-graphemes: tests/graphemes.c src/textedit/grapheme.c src/textedit/grapheme_data.h src/textedit/textedit.h $(CONFIG)
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) $< $(LDLIBS) -o $@


test-textedit: $(BUILD)/test-textedit
	SDL_VIDEO_DRIVER=offscreen SDL_RENDER_DRIVER=software $<

$(BUILD)/test-textedit: tests/textedit.c $(OBJECTS) $(FONT_OBJECT) $(CONFIG)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) $< $(OBJECTS) $(FONT_OBJECT) $(LDLIBS) -o $@
endif
