# Entry point for an application or the repository's sample collection.
LSAF_ROOT := $(abspath $(LSAF_DIR))
CFLAGS ?= -O2
PLATFORM ?= $(if $(filter Darwin,$(shell uname -s)),macos,linux)
ifneq ($(filter web web-run,$(MAKECMDGOALS)),)
ifneq ($(filter windows android android-run,$(MAKECMDGOALS)),)
$(error Build web and other platforms in separate make calls)
endif
endif
ifneq ($(filter windows,$(MAKECMDGOALS)),)
ifneq ($(filter android android-run,$(MAKECMDGOALS)),)
$(error Build Windows and Android in separate make calls)
endif
endif
ifneq ($(filter ios ios-run,$(MAKECMDGOALS)),)
ifneq ($(filter windows android android-run web web-run,$(MAKECMDGOALS)),)
$(error Build iOS and other platforms in separate make calls)
endif
endif
ifneq ($(filter android android-run,$(MAKECMDGOALS)),)
PLATFORM := android
else ifneq ($(filter windows,$(MAKECMDGOALS)),)
PLATFORM := windows
else ifneq ($(filter web web-run,$(MAKECMDGOALS)),)
PLATFORM := web
else ifneq ($(filter ios ios-run,$(MAKECMDGOALS)),)
PLATFORM := ios
endif

ifeq ($(filter linux macos windows android web ios,$(PLATFORM)),)
$(error Unsupported PLATFORM=$(PLATFORM))
endif
ifeq ($(PLATFORM),android)
ifdef ANDROID_PROJECTS
PROJECTS := $(ANDROID_PROJECTS)
endif
endif
ifeq ($(PLATFORM),web)
ifdef WEB_PROJECTS
PROJECTS := $(WEB_PROJECTS)
endif
endif

ifeq ($(PLATFORM),ios)
ifdef IOS_PROJECTS
PROJECTS := $(IOS_PROJECTS)
endif
endif

# Snapshot each project's settings before reading the next app.mk.
define register_app
APPS += $(APP_NAME)
$(APP_NAME)_DIR := $(1)
$(APP_NAME)_SOURCES := $(addprefix $(1)/,$(APP_SOURCES))
$(APP_NAME)_TITLE := $(APP_TITLE)
$(APP_NAME)_ID := $(APP_ID)
$(APP_NAME)_VERSION := $(APP_VERSION)
$(APP_NAME)_ANDROID_CFLAGS := $(APP_ANDROID_CFLAGS)
$(APP_NAME)_IOS_CFLAGS := $(APP_IOS_CFLAGS)
endef

ifdef PROJECTS
$(foreach dir,$(PROJECTS), \
    $(eval APP_ANDROID_CFLAGS :=) \
    $(eval APP_IOS_CFLAGS :=) \
    $(eval include $(dir)/app.mk) \
    $(eval $(call register_app,$(dir))))
else
$(eval $(call register_app,.))
endif

ifeq ($(strip $(APPS)),)
$(error Define APP_NAME in app.mk)
endif

.DEFAULT_GOAL := all
ifeq ($(PLATFORM),linux)
.DEFAULT_GOAL := $(firstword $(APPS))
endif
.PHONY: all run windows android android-run web web-run ios ios-run $(APPS) clean
all: $(APPS)
run: run-$(firstword $(APPS))
windows android web ios: all
android-run web-run ios-run: run

include $(LSAF_ROOT)/mk/$(PLATFORM).mk
# Only the embedded font object needs rebuilding when the selection changes.
EMOJI ?= mono
ifneq ($(words $(EMOJI)),1)
$(error Specify one EMOJI mode)
endif
ifeq ($(filter mono color none,$(EMOJI)),)
$(error Expected EMOJI=mono, color or none)
endif
FONT_MODE := $(if $(filter android,$(PLATFORM)),$(OUT),$(BUILD))/emoji.mode
.PHONY: check-emoji-mode
$(FONT_MODE): check-emoji-mode
	@mkdir -p $(@D)
	@echo "$(EMOJI)" | cmp -s - $@ || echo "$(EMOJI)" > $@

CPPFLAGS += -DLV_USE_DRAW_COUNTERS=1 -I$(LSAF_ROOT)/lvgl
ifneq ($(PLATFORM),android)
include $(LSAF_ROOT)/mk/common.mk
endif
