/*
 *	config_check.h
 *
 *  Compile-time checks to ensure no required configs are missing.
 *  Checks project's discostick_config.h in the project root 
 *
 *	Created by zuidec on 12/27/26
 */

#ifndef CONFIG_CHECK_H
#define CONFIG_CHECK_H	// BEGIN CONFIG_CHECK_H

#ifdef __cplusplus
extern "C" {
#endif

#if !__has_include("discostick_config.h")
#error "discostick_config.h not found, add one to the project's root"
#endif
#include "discostick_config.h"

// Required
#if defined(W25Q16) == defined(W25Q64)
#error "Define exactly one of W25Q16 or W25Q64 in discostick_config.h"
#endif

#ifndef UART_BUFFER_SIZE
#error "Define UART_BUFFER_SIZE in discostick_config.h"
#elif (UART_BUFFER_SIZE <= 0) || (UART_BUFFER_SIZE > 32768) || (UART_BUFFER_SIZE & (UART_BUFFER_SIZE - 1))
#error "UART_BUFFER_SIZE must be a power of 2, 32768 at most"
#endif

#ifdef LFS_CACHE_SIZE
#if (LFS_CACHE_SIZE <= 0) || (4096 % LFS_CACHE_SIZE) != 0
#error "LFS_CACHE_SIZE must divide evenly into 4096"
#endif
#endif

#ifdef LFS_LOOKAHEAD_SIZE
#if (LFS_LOOKAHEAD_SIZE <= 0) || (LFS_LOOKAHEAD_SIZE % 8) != 0
#error "LFS_LOOKAHEAD_SIZE must be a multiple of 8"
#endif
#endif

#ifdef __cplusplus
}
#endif

#endif	// END CONFIG_CHECK_H
