# Makefile
#
# Builds discostick_common's sources into plain .o files -- no archiving,
# so nothing can be silently dropped by the linker the way an unreferenced
# symbol in a .a member would be.
#
# This Makefile knows nothing about which MCU/board it's being built for.
# CC and CFLAGS are expected to be handed down by whatever project includes
# this module (target CPU flags, HAL defines, and that project's own
# include paths). The only -I flags owned here are the ones that make up
# this module's own public interface and vendored dependencies.
#
# BUILD_DIR is overridable so a consuming project can redirect all output
# into its own build tree, keeping this checkout (which may be shared
# across multiple projects as a submodule) free of build artifacts.

V ?= 0
ifeq ($(V),1)
Q :=
else
Q := @
MAKEFLAGS += --no-print-directory
endif

include sources.mk

CC        ?= arm-none-eabi-gcc
BUILD_DIR ?= build

OWN_INCLUDES := -IInc -I3rd_party/littlefs -I3rd_party/nanoprintf

OBJS := $(DISCO_COMMON_SRCS:Src/%.c=$(BUILD_DIR)/%.o) \
        $(DISCO_COMMON_3P_SRCS:3rd_party/littlefs/%.c=$(BUILD_DIR)/littlefs/%.o)
DEPS := $(OBJS:.o=.d)

.PHONY: all clean
all: $(OBJS)
	@echo "discostick_common build up to date"

$(BUILD_DIR)/%.o: Src/%.c sources.mk | $(BUILD_DIR)
	$(Q)$(CC) $(CFLAGS) $(OWN_INCLUDES) -MMD -MP -c $< -o $@

$(BUILD_DIR)/littlefs/%.o: 3rd_party/littlefs/%.c sources.mk | $(BUILD_DIR)/littlefs
	$(Q)$(CC) $(CFLAGS) $(OWN_INCLUDES) -MMD -MP -c $< -o $@

$(BUILD_DIR) $(BUILD_DIR)/littlefs:
	$(Q)mkdir -p $@

-include $(DEPS)

clean:
	@rm -rf $(BUILD_DIR)
