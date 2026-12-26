# Project Name
TARGET = KickiDanielsson

# Default action
.DEFAULT_GOAL := all

# Sources
CPP_SOURCES = src/kicki.cpp src/kicki_voice.cpp

# Keep objects with different board flags separate, even when switching modes.
MODE ?= seed
ifneq ($(MODE),seed)
ifeq ($(MODE),patch-led)
CPP_SOURCES = src/patch_led.cpp
else ifeq ($(MODE),patch-usb)
CPP_SOURCES = src/patch_usb.cpp src/kicki_voice.cpp
else ifeq ($(MODE),patch-demo)
CPP_SOURCES = src/patch.cpp src/kicki_voice.cpp
C_DEFS += -DKICKI_DEMO
else ifeq ($(MODE),patch-live)
CPP_SOURCES = src/patch.cpp src/kicki_voice.cpp
else
$(error Unknown MODE. Choose seed, patch-led, patch-usb, patch-demo or patch-live)
endif
TARGET := Kicki-$(MODE)
override BUILD_DIR := build/$(MODE)
build:
	mkdir -p build
$(BUILD_DIR): | build
program-dfu: all
endif

# Library Locations
LIBDAISY_DIR = libDaisy
DAISYSP_DIR = DaisySP

# Build the libraries before linking the firmware.
.PHONY: build-libs clean-libs clean-all
build-libs:
	$(MAKE) -C $(LIBDAISY_DIR)
	$(MAKE) -C $(DAISYSP_DIR)

clean-libs:
	$(MAKE) -C $(LIBDAISY_DIR) clean
	$(MAKE) -C $(DAISYSP_DIR) clean

clean-all: clean clean-libs

# Core location, and generic Makefile.
SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
include $(SYSTEM_FILES_DIR)/Makefile

$(BUILD_DIR)/$(TARGET).elf: build-libs
