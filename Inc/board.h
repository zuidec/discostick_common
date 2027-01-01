/*
 *	board.h
 *	(enter file description here)
 *
 *	Created by zuidec on 01/01/27
 */

#ifndef BOARD_H
#define BOARD_H	// BEGIN BOARD_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 *	Includes
 */

#include <stdint.h>
#include "hal_shim.h"


/*
 *	Defines
 */



/*
 *	Structs, unions, etc...
 */



/*
 *	Function prototypes
 */

void print_boot_msg(void);
void panic(GPIO_TypeDef* led_port, uint16_t led_pin) __attribute__((noreturn));

#ifdef __cplusplus
}
#endif

#endif	// END BOARD_H
