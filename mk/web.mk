# Emscripten build. Source emsdk_env.sh or set EMSDK in local.mk.
CC := $(if $(EMSDK),$(EMSDK)/upstream/emscripten/)emcc
RUNNER = $(if $(EMSDK),$(EMSDK)/upstream/emscripten/)emrun
BUILD := build/web$(RENDERER_SUFFIX)
EXE := .html
# SDL3 comes from the Emscripten port instead of pkg-config.
PKG_CONFIG := true
CFLAGS += --use-port=sdl3 -ffunction-sections -fdata-sections
WEB_DIR := $(LSAF_ROOT)/platform/web
LINK_DEPS := $(WEB_DIR)/shell.html $(WEB_DIR)/pre.js
LDFLAGS += --use-port=sdl3 -O2 --shell-file $(WEB_DIR)/shell.html --pre-js $(WEB_DIR)/pre.js \
    -sASYNCIFY -sASYNCIFY_STACK_SIZE=65536 -sSTACK_SIZE=1MB -sINITIAL_MEMORY=64MB \
    -sALLOW_MEMORY_GROWTH -sENVIRONMENT=web -sFORCE_FILESYSTEM -lidbfs.js \
    '-sDEFAULT_LIBRARY_FUNCS_TO_INCLUDE=$$FS,$$IDBFS,$$addRunDependency,$$removeRunDependency'
