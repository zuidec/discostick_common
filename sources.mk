# sources.mk.test
#
# Explicit, hand-curated list of discostick_common's translation units.
# Add one line per module as it is introduced and reviewed -- intentionally
# not a $(wildcard Src/*.c) so nothing gets pulled into the build silently.

DISCO_COMMON_SRCS := \
	Src/axis_control.c \
	Src/axis_device.c \
	Src/bitutils.c \
	Src/board.c \
	Src/com_packet.c \
	Src/com_port.c \
	Src/dev_id_strings.c \
	Src/fault_log.c \
	Src/fifo.c \
	Src/input_filter.c \
	Src/lfs_conf.c \
	Src/logger.c \
	Src/nanoprintf.c \
	Src/spi_bus.c \
	Src/qspi_bus.c \
	Src/stepper.c \
	Src/uart.c \
	Src/w25qxx.c 

# Vendored littlefs sources this module actually needs -- deliberately just
# these two files, not a wildcard over 3rd_party/littlefs (which also holds
# its own tests/benches/scripts).
DISCO_COMMON_3P_SRCS := \
	3rd_party/littlefs/lfs.c \
	3rd_party/littlefs/lfs_util.c
