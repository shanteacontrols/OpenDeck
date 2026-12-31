ifneq ($(filter format,$(MAKECMDGOALS)),)
# zenv defines its own format recipe. Load it only for the other goals.
.NOTPARALLEL:
.PHONY: $(MAKECMDGOALS)
format:
	@python3 scripts/code_format.py $(if $(filter 1,$(CHECK)),--check)

$(filter-out format,$(MAKECMDGOALS)):
	+@$(MAKE) $@
else
include $(ZEPHYR_WS)/zenv/make/Makefile

PROJECT_PRESETS_FILE := $(ZENV_PROJECT_ROOT)/app/presets.yml
NON_TARGET_GOALS     := clean clean-all print-%
OPENDECK_OVERLAYS    := $(sort $(wildcard $(ZENV_PROJECT_ROOT)/app/boards/opendeck/*/firmware.overlay))
OPENDECK_TARGET_DIRS := $(patsubst %/,%,$(dir $(OPENDECK_OVERLAYS)))
OPENDECK_TARGETS     := $(notdir $(OPENDECK_TARGET_DIRS))
TARGET               := $(firstword $(OPENDECK_TARGETS))

ifeq ($(strip $(TARGET)),)
    $(error No OpenDeck targets found under $(ZEPHYR_PROJECT)/app/boards/opendeck)
endif

ifneq ($(filter $(TARGET),$(OPENDECK_TARGETS)),$(TARGET))
    $(info Unknown TARGET '$(TARGET)'. Available targets:)
    $(foreach target,$(OPENDECK_TARGETS),$(info   $(target)))
    $(error Unknown TARGET '$(TARGET)')
endif

export TARGET

OPENDECK_OVERLAY := $(ZENV_PROJECT_ROOT)/app/boards/opendeck/$(TARGET)/firmware.overlay
BUILD_DIR_APP    := $(BUILD_DIR_APP)/$(TARGET)
BUILD_DIR_TESTS  := $(BUILD_DIR_TESTS)/$(TARGET)
BOARD            := $(shell sed -n 's/.*zephyr-board[[:space:]]*=[[:space:]]*"\([^"]*\)".*/\1/p' $(OPENDECK_OVERLAY) 2>/dev/null | head -n 1)
endif
