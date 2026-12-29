SDK ?= $(or $(ANDROID_HOME),$(ANDROID_SDK_ROOT),$(HOME)/Android/Sdk)
NDK ?= $(lastword $(sort $(wildcard $(SDK)/ndk/*)))
TOOLS ?= $(SDK)/build-tools/36.0.0
ANDROID_JAR := $(SDK)/platforms/android-36/android.jar
OUT := build/android
ANDROID_DIR := $(LSAF_ROOT)/platform/android
JAVA_SRC := $(LSAF_ROOT)/SDL/android-project/app/src/main/java/org/libsdl/app
ADB := $(SDK)/platform-tools/adb

.PHONY: native
define module_options
$(1)_DIR="$(abspath $($(1)_DIR))" $(1)_SOURCES="$(patsubst $($(1)_DIR)/%,%,$($(1)_SOURCES))" $(1)_ANDROID_CFLAGS="$($(1)_ANDROID_CFLAGS)"
endef

native: $(OUT)/emoji.mode
	$(NDK)/ndk-build -j8 NDK_PROJECT_PATH=. APP_BUILD_SCRIPT=$(ANDROID_DIR)/Android.mk \
	    NDK_APPLICATION_MK=$(ANDROID_DIR)/Application.mk NDK_OUT=$(OUT)/ndk NDK_LIBS_OUT=$(OUT)/libs \
	    EMOJI=$(EMOJI) FONT_MODE=$(abspath $(FONT_MODE)) LSAF_APPS="$(APPS)" $(foreach app,$(APPS),$(call module_options,$(app)))

$(OUT)/classes.dex: $(wildcard $(JAVA_SRC)/*.java) $(ANDROID_DIR)/LsafActivity.java $(ANDROID_DIR)/ImeDeletion.java $(LSAF_ROOT)/mk/android.mk
	mkdir -p $(OUT)/classes
	javac --release 17 -classpath $(ANDROID_JAR) -d $(OUT)/classes $(JAVA_SRC)/*.java $(ANDROID_DIR)/LsafActivity.java $(ANDROID_DIR)/ImeDeletion.java
	jar cf $(OUT)/sdl.jar -C $(OUT)/classes .
	$(TOOLS)/d8 --min-api 24 --lib $(ANDROID_JAR) --output $(OUT) $(OUT)/sdl.jar

KEYSTORE ?= build/android/debug.keystore
$(KEYSTORE):
	mkdir -p $(dir $@)
	keytool -genkeypair -keystore $@ -storepass android -keypass android \
	    -alias androiddebugkey -keyalg RSA -validity 10000 -dname "CN=LSAF Debug"

$(APPS): native $(OUT)/classes.dex $(KEYSTORE) $(ANDROID_DIR)/AndroidManifest.xml.in
	mkdir -p $(OUT)/$@
	sed 's|@ID@|$($@_ID)|g; s|@TITLE@|$($@_TITLE)|g; s|@VERSION@|$($@_VERSION)|g' $(ANDROID_DIR)/AndroidManifest.xml.in > $(OUT)/$@/AndroidManifest.xml
	$(TOOLS)/aapt2 link -I $(ANDROID_JAR) --manifest $(OUT)/$@/AndroidManifest.xml -o $(OUT)/$@/base.apk
	cp $(OUT)/classes.dex $(OUT)/$@/
	for abi in arm64-v8a x86_64; do \
	    mkdir -p $(OUT)/$@/lib/$$abi && \
	    cp $(OUT)/libs/$$abi/libSDL3.so $(OUT)/$@/lib/$$abi/ && \
	    cp $(OUT)/libs/$$abi/lib$@.so $(OUT)/$@/lib/$$abi/libmain.so || exit 1; \
	done
	cd $(OUT)/$@ && zip -q -0 base.apk classes.dex lib/*/*.so
	$(TOOLS)/zipalign -f -P 16 4 $(OUT)/$@/base.apk $(OUT)/$@/aligned.apk
	$(TOOLS)/apksigner sign --ks $(KEYSTORE) --ks-pass pass:android --out $(OUT)/$@.apk $(OUT)/$@/aligned.apk
	$(TOOLS)/apksigner verify $(OUT)/$@.apk

run-%: %
	$(ADB) install --no-incremental -r $(OUT)/$*.apk
	$(ADB) shell am start -W -n $($*_ID)/org.libsdl.app.LsafActivity


.PHONY: clean
clean:
	rm -rf $(OUT)/obj $(OUT)/ndk $(OUT)/libs $(OUT)/classes
	rm -rf $(addprefix $(OUT)/,$(APPS))
	rm -f $(OUT)/*.apk $(OUT)/*.idsig $(OUT)/classes.dex $(OUT)/sdl.jar
