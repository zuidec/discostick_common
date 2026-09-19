# discostick_common

Shared firmware library for the discostick collective STM32 projects: bus
abstraction, external SPI/QSPI flash + littlefs storage, a UART framing
protocol, stepper/axis control, and small utilities. Intended to be vendored
as a git submodule into each board project and built with its own Makefile
(see [Makefile integration](#makefile-integration)).

## Layout

```
Inc/          public headers (this module's interface)
Src/          implementation
3rd_party/    vendored dependencies (littlefs, nanoprintf), each its own submodule
Makefile      builds Src/*.c (+ the littlefs sources it needs) to plain .o files
sources.mk    explicit, hand-curated list of translation units
```

`Makefile` does not archive objects into a `.a` — it hands back a flat set of
`.o` files so nothing can be silently dropped by the linker the way an
unreferenced symbol in an archive member can be.

## APIs

### Bus abstraction — `bus.h`, `spi_bus.h`, `qspi_bus.h`

`bus.h` defines a transport-agnostic command interface (`bus_t`) used by the
flash driver: a `read`/`write` function pointer pair plus a `void* ctx`, each
call carrying opcode, address (0-4 bytes), dummy cycles, and a data phase.

```
struct bus { bus_write_fn write; bus_read_fn read; void* ctx; };
```

`spi_bus.h` and `qspi_bus.h` are concrete backends that fill in a `bus_t`
from a HAL SPI/QSPI handle:

```c
int  spi_bus_init(bus_t* bus, spi_bus_ctx_t* ctx);
void spi_bus_set_timeout(spi_bus_ctx_t* ctx, uint32_t millis);

int  qspi_bus_init(bus_t* bus, qspi_bus_ctx_t* ctx);
void qspi_bus_set_timeout(qspi_bus_ctx_t* ctx, uint32_t millis);
```

`spi_bus_ctx_t` / `qspi_bus_ctx_t` hold the HAL handle, CS GPIO (SPI only),
and a timeout. Any code consuming a `bus_t` (e.g. `w25qxx`) doesn't need to
know which backend it's talking to.

### External flash — `w25qxx.h`

Driver for Winbond W25Qxx SPI/QSPI NOR flash, built on top of a `bus_t`.
Device variant (`W25Q16`/`W25Q64`) is selected by `#define` at the top of the
header.

```c
int32_t  w25q_init(bus_t* flash_dev);
uint64_t w25q_get_id(bus_t* flash_dev);
uint32_t w25q_get_jedec_id(bus_t* flash_dev);

int32_t  w25q_read(bus_t* flash_dev, uint32_t address, uint8_t* buffer, uint16_t buffer_size);
int32_t  w25q_write(bus_t* flash_dev, uint32_t address, uint8_t* buffer, uint16_t bytes_to_write);

void w25q_enable_write(bus_t* flash_dev);
void w25q_enable_vsr_write(bus_t* flash_dev);
void w25q_disable_write(bus_t* flash_dev);

void w25q_sector_erase_4k(bus_t* flash_dev, uint32_t address);
void w25q_block_erase_32k(bus_t* flash_dev, uint32_t address);
void w25q_block_erase_64k(bus_t* flash_dev, uint32_t address);
bool w25q_chip_erase(bus_t* flash_dev, uint32_t confirmation_code); // confirmation from w25q_get_chip_erase_confirmation()

uint8_t w25q_read_SR1(bus_t* flash_dev);
uint8_t w25q_read_SR2(bus_t* flash_dev);
uint8_t w25q_read_SR3(bus_t* flash_dev);
void    w25q_write_SR1(bus_t* flash_dev, uint8_t state, uint8_t mask);
void    w25q_write_SR2(bus_t* flash_dev, uint8_t state, uint8_t mask);
void    w25q_write_SR3(bus_t* flash_dev, uint8_t state, uint8_t mask);

void w25q_enable_qspi(bus_t* flash_dev);
void w25q_disable_qspi(bus_t* flash_dev);
void w25q_reset(bus_t* flash_dev);
void w25q_power_down(bus_t* flash_dev);
void w25_release_power_down(bus_t* flash_dev);
```

Device parameters (`W25Q_PAGE_SIZE`, `W25Q_BLOCK_SIZE`, `W25Q_CAPACITY`,
command opcodes, status register bitmasks) are all exposed as macros for
callers that need to work below the read/write/erase API.

### Filesystem — `lfs_conf.h` (vendored `littlefs` in `3rd_party/littlefs`)

Thin wrapper around littlefs, configured to sit on a `w25qxx`-backed `bus_t`.
`LFS_CACHE_SIZE`, `LFS_READ_SIZE`, `LFS_LOOKAHEAD_SIZE`, and
`LFS_BLOCK_CYCLES` are overridable via `#define` before this header is
included.

```c
void    format_flashfs(bus_t* flash_dev);
int32_t init_flashfs(bus_t* flash_dev);

int32_t read_file(const char* filename, uint8_t* data, uint32_t size);
int32_t save_file(const char* filename, const uint8_t* data, uint32_t size);

int32_t load_calibration(uint8_t axis, uint8_t* data, uint32_t size);
int32_t save_calibration(uint8_t axis, uint8_t* data, uint32_t size);
```

Negative return values are `enum fs_error` (`FS_ERR_MNT_FAIL`,
`FS_ERR_OPEN_FAIL`, `FS_ERR_READ_FAIL`, `FS_ERR_WRITE_FAIL`,
`FS_ERR_CLOSE_FAIL`, `FS_ERR_NO_AXIS`, `FS_ERR_NO_INIT`), chosen to not
collide with littlefs's or the flash driver's own negative error codes.

### Communication protocol — `com_packet.h`, `uart.h`, `fifo.h`

`com_packet_t` is a fixed-size (`COM_PACKET_T_SIZE` = header + 128B payload),
CRC32-checked packet used for inter-board communication over UART.

```c
void        com_packet_logger_cb(void(*log_cb)(const char*, ...));
bool        com_packet_init(com_addr_t src_address,
                             uint32_t(*crc32_cb)(uint32_t*, uint32_t),
                             uint32_t(*gettick_cb)(void));

void        com_packet_create(com_packet_t* packet, com_addr_t addr, uint8_t* data, uint32_t size);
void        com_packet_create_cmd(com_packet_t* packet, com_addr_t addr, cmd_type_t command,
                                   uint8_t* para_data, uint32_t para_size);
void        com_packet_create_special(com_packet_t* packet, com_addr_t addr, packet_type_t packet_type,
                                       uint8_t* para_data, uint32_t para_size);
cmd_type_t  com_packet_get_cmd(com_packet_t* packet);
void        com_packet_clear(com_packet_t* packet);
packet_type_t com_packet_parse(com_packet_t* packet, uint8_t* data, uint32_t size);
```

`com_packet_init` requires a CRC32 callback (e.g. the STM32 hardware CRC
peripheral) and a millisecond tick callback — parsing a partial packet times
out after `PARSE_TIMEOUT_MS`. `com_addr_t` enumerates the logical bus
addresses (`COM_ADDR_CYCLIC`, `COM_ADDR_COLL`, `COM_ADDR_PEDAL`,
`COM_ADDR_CTRL`); `cmd_type_t` enumerates the command opcodes
(`CMD_GET_POS`, `CMD_SET_CAL`, `CMD_STEP_ON`, ...) carried in
`COM_PACKET_CMD` packets.

`uart.h` is the interrupt/DMA-driven transport `com_packet_t` rides on: each
`uart_handle_t` wraps a HAL `UART_HandleTypeDef` with a DMA ring buffer and
TX/RX `fifo_buffer_t` (`fifo.h`) queues.

```c
uart_status_t uart_init(uart_handle_t* uart, UART_HandleTypeDef* h_uart);
void          uart_deinit(uart_handle_t* uart);
uint8_t       uart_register_instance(uart_handle_t* uart);   // up to MAX_UART_COUNT (8) instances
void          uart_unregister_instance(uart_handle_t* uart);
uart_handle_t* get_uart_handle(UART_HandleTypeDef* huart);   // look up by HAL handle, e.g. from an ISR

uart_status_t uart_update(uart_handle_t* uart);               // pump the DMA ring buffer into rx_fifo
uint32_t      uart_read(uart_handle_t* uart, uint8_t* data, uint32_t size);
uint32_t      uart_write(uart_handle_t* uart, uint8_t* data, uint32_t size);
void          uart_write_packet(uart_handle_t* uart, com_packet_t* packet);
```

`fifo.h` is the generic ring buffer both `uart_handle_t` and higher-level
code can use directly:

```c
void     fifo_init(fifo_buffer_t* fifo, uint8_t* buffer, uint32_t size); // size must be a power of 2
bool     fifo_is_empty(fifo_buffer_t* fifo);
uint32_t fifo_bytes_available(fifo_buffer_t* fifo);
uint32_t fifo_write(fifo_buffer_t* fifo, uint8_t* data, uint32_t size);
uint32_t fifo_read(fifo_buffer_t* fifo, uint8_t* data, uint32_t size);
void     fifo_flush_unread(fifo_buffer_t* fifo);
uint8_t  fifo_peek(fifo_buffer_t* fifo, uint32_t peek_distance);
uint32_t fifo_peek_continuous(fifo_buffer_t* fifo, uint8_t* data, uint32_t distance, uint32_t size);
void     fifo_push_read_index(fifo_buffer_t* fifo, uint32_t distance);
```

### Motion / axis control — `stepper.h`, `axis_control.h`, `calibration.h`, `input_filter.h`

`stepper.h` drives a step/dir/enable stepper (NEMA-17 defaults) off a HAL
timer:

```c
void     stepper_enable(stepper_handle_t* motor);
void     stepper_disable(stepper_handle_t* motor);
void     stepper_master_enable(stepper_handle_t* motor);   // gates stepper_enable/disable
void     stepper_master_disable(stepper_handle_t* motor);
void     stepper_set_dir(stepper_handle_t* motor, stepper_dir direction);
void     stepper_set_rpm(stepper_handle_t* motor, uint32_t rpm);
void     stepper_move(stepper_handle_t* motor, float angle);
uint32_t angle_to_steps(stepper_handle_t* motor, float angle);
```

`input_filter.h` is a small exponential (single-pole) filter used to smooth
axis readings:

```c
void  input_filter_init(input_filter_t* filter, float alpha);
void  input_filter_set_alpha(input_filter_t* filter, float alpha);
float input_filter_update(input_filter_t* filter, float input);
```

`axis_control.h` ties a `stepper_handle_t`, an `input_filter_t`, and a set of
calibration factors together into an `axis_handle_t` for one physical axis
(`axis_pitch`, `axis_roll`, `axis_yaw`, `axis_thrust`, `axis_l_brake`,
`axis_r_brake`), and owns the calibration math:

```c
int16_t apply_calibration(axis_calibration_factors_t* cal, int16_t input);
void    set_calibration(axis_calibration_factors_t* cal, uint8_t* data, uint8_t data_size);
void    get_calibration(axis_calibration_factors_t* cal, uint8_t* data, uint8_t data_size);
void    clear_calibration(axis_calibration_factors_t* cal);
void    recalculate_calibration(axis_calibration_factors_t* cal);   // derive step sizes/range from physical/logical bounds
void    save_calibrations(axis_calibration_factors_t* cal[], uint8_t calibration_count);
bool    verify_calibration(axis_calibration_factors_t* cal);
```

`calibration.h` re-declares this same calibration API (both are implemented
in `Src/axis_control.c`) and additionally exposes:

```c
void load_calibrations(axis_calibration_factors_t* cal[], uint8_t calibration_count);
```

### Utilities

`bitutils.h` — byte-buffer <-> integer/float packing helpers used throughout
the packet and calibration code (big-endian-style byte order):

```c
int16_t  u8_to_i16(const uint8_t* num);
uint32_t u8_to_u32(const uint8_t* num);
float    u8_to_float(const uint8_t* num);
uint8_t  i16_high_to_u8(int16_t num);
uint8_t  i16_low_to_u8(int16_t num);
void     i16_to_u8(int16_t num, uint8_t* data);
void     float_to_u8(float num, uint8_t* data);
void     u32_to_u8(uint32_t num, uint8_t* data);
```

`dev_id_strings.h` — maps an STM32 `DBGMCU` device ID to a human-readable
family string:

```c
const char* get_stm32_family_str(uint16_t dev_id);
```

`logger.h` (implemented in `Src/logger.c`, built on `nanoprintf`) — logging
and the project's hard fault / error handler:

```c
void log_error(const char* err, ...);
void log_warning(const char* warn, ...);
void log_info(const char* info, ...);
void log_debug(const char* debug, ...);
void log_trace(const char* trace, ...);
void log_printf(const char* fmt, ...);

void _Hardfault_Handler(sContextStateFrame* frame);
void _Error_Handler(const char* file, int line);          // call via the Error_Handler() macro
const char* get_hal_error_string(uint32_t err);
```

`hal_shim.h` — just `#include "main.h"`, giving the rest of this module a
single place to pull in the consuming project's HAL/CubeMX-generated types
(`GPIO_TypeDef`, `UART_HandleTypeDef`, etc.) without hardcoding a family.

## Makefile integration

`Makefile` here knows nothing about which MCU/board it's building for — it
only owns the `-I` flags for its own public headers and vendored
dependencies (`Inc`, `3rd_party/littlefs`, `3rd_party/nanoprintf`). Everything
else (`CC`, `CFLAGS` — target CPU flags, HAL/CMSIS defines, the consuming
project's own include paths) is handed down by the parent build, because
several headers here (`hal_shim.h`, `stepper.h`, `uart.h`) pull in the
project's own `main.h` for HAL types. `BUILD_DIR` is overridable so build
output never lands inside this checkout, which may be shared as a submodule
across multiple projects.

A parent Makefile drives it with a recursive `make -C`, then links the
resulting flat `.o` files (no `.a` is produced) into its own executable:

```make
DISCO_DIR       := Drivers/discostick_common
# abspath: CFLAGS is handed to a recursive `make -C`, which changes
# directory before these get used -- relative paths would resolve wrong.
DISCO_INCLUDES  := -I$(abspath $(DISCO_DIR)/Inc)
DISCO_BUILD_DIR := $(abspath build/discostick_common)

CFLAGS := $(MCU_FLAGS) $(DEFS) $(PROJECT_INCLUDES) $(DISCO_INCLUDES)

.PHONY: discostick_common
discostick_common:
	$(MAKE) -C $(DISCO_DIR) CC=$(CC) CFLAGS="$(CFLAGS)" BUILD_DIR=$(DISCO_BUILD_DIR)

$(ELF): discostick_common $(YOUR_OBJS)
	$(CC) -o $@ $(YOUR_OBJS) \
		$(wildcard $(DISCO_BUILD_DIR)/*.o) $(wildcard $(DISCO_BUILD_DIR)/littlefs/*.o) \
		$(LDFLAGS)

clean:
	rm -rf build
	$(MAKE) -C $(DISCO_DIR) clean
```

Notes:

- `discostick_common` is always re-entered; whether anything actually
  recompiles is left up to the `.o`/`.d` timestamps inside its own
  `BUILD_DIR`, so this is safe to depend on unconditionally from `$(ELF)`.
- If a project-owned file (e.g. its `main.c`) also needs `discostick_common`'s
  public headers, add `-I$(DISCO_DIR)/Inc` (and the `3rd_party` paths, if it
  reaches into littlefs/nanoprintf directly) to that file's own `CFLAGS` —
  the module's `Makefile` only applies those `-I` flags to its own sources.
- Checking this module out as a submodule pulls in its own nested submodules
  (`3rd_party/littlefs`, `3rd_party/nanoprintf`); use
  `git submodule update --init --recursive`.
