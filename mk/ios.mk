# iOS build with the Xcode toolchain. SDL3 comes from the pinned submodule.
IOS_SDK ?= iphonesimulator
IOS_MIN ?= 15.0
IOS_ARCH ?= $(if $(filter iphoneos,$(IOS_SDK)),arm64,$(shell uname -m))
IOS_TARGET := $(IOS_ARCH)-apple-ios$(IOS_MIN)$(if $(filter iphonesimulator,$(IOS_SDK)),-simulator)
IOS_PLATFORM := $(if $(filter iphoneos,$(IOS_SDK)),iPhoneOS,iPhoneSimulator)
# Device installs need a signing identity and a matching provisioning profile.
IOS_IDENTITY ?= -
IOS_PROFILE ?=
IOS_DEVICE ?= $(if $(filter iphonesimulator,$(IOS_SDK)),booted)

CC := xcrun --sdk $(IOS_SDK) clang -target $(IOS_TARGET)
BUILD := build/ios/$(IOS_SDK)$(RENDERER_SUFFIX)
BIN := $(BUILD)/bin
CLEAN_BINS := build/ios
IOS_DIR := $(LSAF_ROOT)/platform/ios
SDL_BUILD := $(abspath $(BUILD))/sdl
SDL_FRAMEWORK := $(SDL_BUILD)/SDL3.framework
SDL_PROJECT := $(LSAF_ROOT)/SDL/Xcode/SDL/SDL.xcodeproj
PKG_CONFIG := true
CPPFLAGS += -I$(LSAF_ROOT)/SDL/include
SDL_LIBS := -F$(SDL_BUILD) -framework SDL3
LINK_DEPS := $(SDL_FRAMEWORK)/SDL3
LDFLAGS += -Wl,-dead_strip -Wl,-rpath,@executable_path/Frameworks

# SDL embeds precompiled shaders, so skip the .metal sources, which would
# require Xcode's optional Metal Toolchain.
$(SDL_FRAMEWORK)/SDL3: $(SDL_PROJECT)/project.pbxproj
	xcodebuild -quiet -project $(SDL_PROJECT) -target SDL3 -configuration Release -sdk $(IOS_SDK) \
	    ARCHS=$(IOS_ARCH) IPHONEOS_DEPLOYMENT_TARGET=$(IOS_MIN) CODE_SIGNING_ALLOWED=NO 'EXCLUDED_SOURCE_FILE_NAMES=*.metal' \
	    SYMROOT=$(SDL_BUILD)/products OBJROOT=$(SDL_BUILD)/obj CONFIGURATION_BUILD_DIR=$(SDL_BUILD) build
	@test -s $@ || { rm -f $@; echo "xcodebuild produced no SDL3 binary" >&2; exit 1; }
	touch $@

# Bundle identifiers cannot contain underscores.
ios_id = $(subst _,-,$($(1)_ID))

$(BIN):
	@mkdir -p $@

define ios_bundle
$(BIN)/$(1): $(SDL_FRAMEWORK)/SDL3 | $(BIN)
$(patsubst %.c,$(BUILD)/app/%.o,$($(1)_SOURCES)): CFLAGS += $($(1)_IOS_CFLAGS)
$(1): $(BUILD)/$(1).app
$(BUILD)/$(1).app: $(BIN)/$(1) $(IOS_DIR)/Info.plist.in $(MAKEFILE_LIST) $(IOS_PROFILE)
	rm -rf $$@ $$@.tmp
	mkdir -p $$@.tmp/Frameworks
	cp $(BIN)/$(1) $$@.tmp/
	cp -R $(SDL_FRAMEWORK) $$@.tmp/Frameworks/
	sed 's|@NAME@|$(1)|g; s|@ID@|$(call ios_id,$(1))|g; s|@TITLE@|$($(1)_TITLE)|g; s|@VERSION@|$($(1)_VERSION)|g; s|@PLATFORM@|$(IOS_PLATFORM)|g; s|@MIN@|$(IOS_MIN)|g' $(IOS_DIR)/Info.plist.in > $$@.tmp/Info.plist
	codesign --force --sign "$(IOS_IDENTITY)" $$@.tmp/Frameworks/SDL3.framework
ifneq ($(IOS_PROFILE),)
	cp "$(IOS_PROFILE)" $$@.tmp/embedded.mobileprovision
	security cms -D -i "$(IOS_PROFILE)" -o $(BUILD)/$(1).profile.plist
	plutil -extract Entitlements xml1 -o $(BUILD)/$(1).entitlements $(BUILD)/$(1).profile.plist
	sed -i '' 's|\.\*</string>|.$(call ios_id,$(1))</string>|' $(BUILD)/$(1).entitlements
endif
	codesign --force --sign "$(IOS_IDENTITY)" $(if $(IOS_PROFILE),--entitlements $(BUILD)/$(1).entitlements) $$@.tmp
	mv $$@.tmp $$@
endef
$(foreach app,$(APPS),$(eval $(call ios_bundle,$(app))))

ifeq ($(IOS_SDK),iphoneos)
RUN_APP = $(if $(IOS_DEVICE),,$$(error Set IOS_DEVICE. List devices with xcrun devicectl list devices))\
    xcrun devicectl device install app --device "$(IOS_DEVICE)" $(BUILD)/$(1).app && \
    xcrun devicectl device process launch --terminate-existing --device "$(IOS_DEVICE)" $(call ios_id,$(1))
else
RUN_APP = xcrun simctl install "$(IOS_DEVICE)" $(BUILD)/$(1).app && \
    xcrun simctl launch --terminate-running-process "$(IOS_DEVICE)" $(call ios_id,$(1))
endif
