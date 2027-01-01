/*
 *	board_info.c
 *
 *	Created by zuidec on 01/01/27
 */

#include "board.h"
#include "hal_shim.h"
#include "logger.h"
#include "dev_id_strings.h"

void print_boot_msg(void) {
    RCC_ClkInitTypeDef clk;
    uint32_t flash_latency;
    HAL_RCC_GetClockConfig(&clk, &flash_latency);

    log_printf("\n\033[0;37mBooting from internal flash...\n");
    log_printf("Device family: %s, Device revision: 0x%04lx\n", get_stm32_family_str((uint16_t)HAL_GetDEVID()), HAL_GetREVID());
    log_printf("Device UID: %08lx%08lx%08lx\n", HAL_GetUIDw0(), HAL_GetUIDw1(), HAL_GetUIDw2());
    log_printf("sysclk: %lu, hclk: %lu, pclk1: %lu, pclk2: %lu, flash_latency: %lu\n",
               HAL_RCC_GetSysClockFreq(), HAL_RCC_GetHCLKFreq(), HAL_RCC_GetPCLK1Freq(), HAL_RCC_GetPCLK2Freq(), flash_latency);
}

void panic(GPIO_TypeDef* led_port, uint16_t led_pin) {
    uint32_t last_toggle = HAL_GetTick();
    while(1) {
        if(HAL_GetTick() - last_toggle >= 500) {
            last_toggle = HAL_GetTick();
            HAL_GPIO_TogglePin(led_port, led_pin);
        }
    }
}
