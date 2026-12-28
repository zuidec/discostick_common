# discostick_common

Code shared by the discostick projects: UART and packet handling, external flash
and filesystem, stepper and axis control, and logging. Each project includes it
as a submodule in `Drivers/discostick_common`.

The headers in `Inc/` are the API reference. This file covers what a project has
to provide to use it. `discostick_collective` is the working example.

## 1. Add the submodule

```
git submodule add ../discostick_common.git Drivers/discostick_common
git submodule update --init --recursive
```

The relative URL means "same server as this project". `--recursive` is needed for
littlefs and nanoprintf.

## 2. CubeMX settings

- **Each UART:** RX DMA circular, TX DMA normal, both byte width with memory
  increment. Turn on the DMA stream interrupts **and** the UART global interrupt.
- **CRC:** enabled. On the H7, set the input data format to **words**, or its
  CRCs won't match the F4 boards.
- **SPI flash:** 8-bit, mode 0, software NSS, plus a GPIO output for chip select.
- **HAL modules:** GPIO, DMA, SPI, TIM and UART must all be enabled, even if the
  project doesn't use a stepper or flash. QSPI is optional, and `qspi_bus.c`
  compiles to nothing without it.
- **H7 only:** DMA1 and DMA2 can't reach DTCM RAM, so UART handles must be placed
  in another RAM region.

## 3. Project settings

Copy `discostick_config_template.h` to the project's root, next to the Makefile,
as `discostick_config.h`. Commit it with the project. These have to be set, or
the build stops with an error:

- **Flash chip:** exactly one of `W25Q16` or `W25Q64`
- **`UART_BUFFER_SIZE`:** a power of 2, 32768 at most

Everything else in the file is optional and shows its default. Debug and trace
logging are **off** unless turned on there.

When adding a setting to the library, put its default in the header or source
file that uses it, inside an `#ifndef`, and include `config_check.h` there. Checks
go in `config_check.h`, and the setting should be listed in the template.

## 4. main.h

The library gets its HAL types from the project's `main.h`.

`logger.h` replaces `Error_Handler()` with a macro that logs the file and line,
so CubeMX's version has to be hidden. In `main.h`:

```c
/* USER CODE BEGIN EM */
#ifdef USE_HAL_ERRORHANDLER
/* USER CODE END EM */

void Error_Handler(void);

/* USER CODE BEGIN EFP */
#endif
/* USER CODE END EFP */
```

Do the same around the `Error_Handler()` function at the bottom of `main.c`, and
leave `USE_HAL_ERRORHANDLER` undefined. Every generated file that calls
`Error_Handler()` (`adc.c`, `usart.c`, `tim.c` and so on) then needs
`#include "logger.h"` in one of its user code sections.

## 5. Code the project provides

**Log output.** The log functions use `printf`, so `_write` decides where it goes:

```c
int _write(int fd, char *ptr, int len) {
    if(uart_log != NULL)    {
        uart_write(uart_log, (uint8_t*)ptr, len);
    }
    else    {
        HAL_UART_Transmit(&huart3, (uint8_t*)ptr, len, HAL_MAX_DELAY);
    }
    return len;
}
```

**Hard fault dump.** In `HardFault_Handler()` in `stm32xxxx_it.c`:

```c
HARDFAULT_HANDLING_ASM();
```

**Packets.** Each board needs a CRC callback, a function that picks the port for
an address, and a command handler:

```c
uint32_t crc_cb(uint32_t* buffer, uint32_t size) {
    return HAL_CRC_Calculate(&hcrc, buffer, size);
}

const com_port_cfg_t cp_config = {
    .addr          = COM_ADDR_COLL,     // this board
    .get_addr_port = port_addr_cb,      // return NULL for unknown addresses
    .command_cb    = command_cb,        // required: return ACK, NACK or REPLY
    .receive_cb    = NULL               // optional: reports and command replies
};
```

**Startup order:**

```c
uart_init(&uart_2, &huart2);
spi_bus_init(&f_handle, &spi_ctx);
init_flashfs(&f_handle);
com_packet_init(COM_ADDR_COLL, crc_cb, HAL_GetTick);
com_port_init(&console_port, &uart_2, &cp_config);
```

**Main loop:**

```c
com_port_update(&console_port);     // every com_port; also updates its UART
uart_update(uart_log);              // every UART without a com_port
```

**Don't define these in the project**, because `uart.c` already does:
`HAL_UARTEx_RxEventCallback`, `HAL_UART_TxCpltCallback` and
`HAL_UART_ErrorCallback`.

## 6. Makefile

The library builds with the project's compiler and flags, and produces plain
`.o` files that the project links. Add this to the project's Makefile:

```make
DISCO_DIR       := Drivers/discostick_common
DISCO_BUILD_DIR := $(abspath $(BUILD_DIR)/discostick_common)
DISCO_INCLUDES  := -I$(DISCO_DIR)/Inc -I$(DISCO_DIR)/3rd_party/littlefs -I$(DISCO_DIR)/3rd_party/nanoprintf

.PHONY: discostick_common
discostick_common:
	$(MAKE) -C $(DISCO_DIR) CC=$(CC) CFLAGS="$(CFLAGS)" BUILD_DIR=$(DISCO_BUILD_DIR)
```

Add `$(DISCO_INCLUDES)` when compiling the project's own files, then link the
library's objects:

```make
$(ELF): discostick_common $(OBJS)
	$(CC) -o $@ $(OBJS) \
		$(wildcard $(DISCO_BUILD_DIR)/*.o) $(wildcard $(DISCO_BUILD_DIR)/littlefs/*.o) \
		$(LDFLAGS)
```

- **Use `$(abspath ...)` for every `-I` path in `CFLAGS`.** The library builds from
  its own folder, so relative paths would break.
- `CFLAGS` needs the CPU flags, the HAL defines (`-DUSE_HAL_DRIVER
  -DSTM32F407xx`) and include paths for the project root (`-I$(abspath .)`, for
  `discostick_config.h`), `Core/Inc`, the HAL and CMSIS.
- Use Arm's or ST's toolchain, not openSUSE's package. The collective's README
  explains why.
- New library source files go in `sources.mk`.

For CubeIDE, add the project root and the same three include paths, and exclude
these from the build:
`littlefs/{bd,benches,runners,scripts,tests}` and `nanoprintf/{tests,examples}`.

## 7. Flashing

`scripts/flash.sh` finds a board by its chip's unique ID, so it doesn't matter
which ST-Link it's on or how many are connected. It won't flash unless exactly
one board with the right name is connected. It needs `STM32_Programmer_CLI`.

```make
flash: all
	bash $(DISCO_DIR)/scripts/flash.sh $(ELF) collective
```

To add a board, connect it and run `make flash` from a project whose own board
**isn't** connected. The script stops and lists the new board's ID as `unknown`.
Add that ID and a name to `scripts/boards.conf`.

A chip other than the F405/F407 or H743 also needs its device ID and unique ID
address added to `flash.sh`.

## Gotchas

- **The flash chip setting has to match the board.** If it doesn't, the filesystem
  won't mount and the project may offer to reformat. Fix the setting instead,
  because reformatting erases the saved calibration and settings.
- **`stepper.c` always uses TIM4** for step pulses, whatever timer is in the
  stepper handle.
- **`w25qxx.c` and `_Error_Handler()` contain `bkpt` instructions.** Without a
  debugger attached, hitting one causes a hard fault.
- **One command at a time per port.** `com_port_send_cmd()` replaces any command
  still waiting for a response.
- **Every command gets one response**: ACK, NACK or a reply. Responses and normal
  reports are never answered. No response means it was lost, so the sender
  retries (3 attempts, 500 ms apart by default). Commands must be safe to run
  twice.
