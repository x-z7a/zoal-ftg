SHELL := /bin/bash

ROOT_DIR := $(CURDIR)
BUILD_DIR ?= $(ROOT_DIR)/build
PLUGIN_BUILD_DIR ?= $(ROOT_DIR)/build-plugin
BUILD_TYPE ?= Release
ZOAL_FTG_XPLANE_SDK ?= $(ROOT_DIR)/sdk
SDK_SENTINEL := $(ZOAL_FTG_XPLANE_SDK)/XPLM/XPLMInstance.h
XPLANE_PLUGINS_DIR ?= $(HOME)/X-Plane 12/Resources/plugins

# The default Windows generator is Visual Studio; the plugin ships from MinGW.
ifeq ($(OS),Windows_NT)
CMAKE_GENERATOR := -G "MinGW Makefiles"
endif

.PHONY: help test plugin install-plugin clean
.DEFAULT_GOAL := help

help:
	@echo "zoal-ftg - follow the greens for X-Plane plugins"
	@echo
	@echo "  test            build and run the SDK-free tests"
	@echo "  plugin          build libzoal_ftg and the example plugin (fetches the X-Plane SDK)"
	@echo "  install-plugin  copy the example into X-Plane (XPLANE_PLUGINS_DIR=)"
	@echo "  clean           remove build outputs, keeping sdk/"

test:
	cmake -S . -B "$(BUILD_DIR)" -DCMAKE_BUILD_TYPE="$(BUILD_TYPE)" -DZOAL_FTG_BUILD_LIBRARY=OFF -DZOAL_FTG_BUILD_EXAMPLE=OFF
	cmake --build "$(BUILD_DIR)" --config "$(BUILD_TYPE)" --parallel
	ctest --test-dir "$(BUILD_DIR)" -C "$(BUILD_TYPE)" --output-on-failure

$(SDK_SENTINEL):
	cmake -DZOAL_FTG_XPLANE_SDK="$(ZOAL_FTG_XPLANE_SDK)" -P cmake/SetupXPlaneSDK.cmake

plugin: $(SDK_SENTINEL)
	cmake -S . -B "$(PLUGIN_BUILD_DIR)" $(CMAKE_GENERATOR) -DCMAKE_BUILD_TYPE="$(BUILD_TYPE)" -DZOAL_FTG_BUILD_TESTS=OFF -DZOAL_FTG_XPLANE_SDK="$(ZOAL_FTG_XPLANE_SDK)"
	cmake --build "$(PLUGIN_BUILD_DIR)" --parallel

install-plugin: plugin
	cmake -E copy_directory "$(PLUGIN_BUILD_DIR)/zoal-ftg-example" "$(XPLANE_PLUGINS_DIR)/zoal-ftg-example"

clean:
	cmake -E rm -rf "$(BUILD_DIR)" "$(PLUGIN_BUILD_DIR)"
