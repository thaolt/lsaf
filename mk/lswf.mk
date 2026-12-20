# Entry point for an application or the repository's sample collection.
LSWF_ROOT := $(abspath $(LSWF_DIR))
CFLAGS ?= -O2
PLATFORM ?= $(if $(filter Darwin,$(shell uname -s)),macos,linux)
ifneq ($(filter windows,$(MAKECMDGOALS)),)
ifneq ($(filter android android-run,$(MAKECMDGOALS)),)
$(error Build Windows and Android in separate make calls)
endif
endif
ifneq ($(filter android android-run,$(MAKECMDGOALS)),)
PLATFORM := android
else ifneq ($(filter windows,$(MAKECMDGOALS)),)
PLATFORM := windows
endif

ifeq ($(filter linux macos windows android,$(PLATFORM)),)
$(error Unsupported PLATFORM=$(PLATFORM))
endif
ifeq ($(PLATFORM),android)
ifdef ANDROID_PROJECTS
PROJECTS := $(ANDROID_PROJECTS)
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
endef

ifdef PROJECTS
$(foreach dir,$(PROJECTS), \
    $(eval APP_ANDROID_CFLAGS :=) \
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
.PHONY: all run windows android android-run $(APPS) clean
all: $(APPS)
run: run-$(firstword $(APPS))
windows android: all
android-run: run

include $(LSWF_ROOT)/mk/$(PLATFORM).mk
ifneq ($(PLATFORM),android)
include $(LSWF_ROOT)/mk/common.mk
endif
