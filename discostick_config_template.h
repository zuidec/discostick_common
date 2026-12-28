/*
 *	discostick_config_template.h
 *
 *  Copy to the project's root as discostick_config.h and edit it there.
 *  Settings only: don't include any headers here.
 *
 *	Created by zuidec on 12/27/26
 */

#ifndef DISCOSTICK_CONFIG_H
#define DISCOSTICK_CONFIG_H	// BEGIN DISCOSTICK_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

/******************************************************************************
 *      Required: the build stops if these aren't set
 *****************************************************************************/

// Flash chip, uncomment exactly one
//#define W25Q16
//#define W25Q64

// Size of each UART's RX, TX and DMA buffers in bytes
// Must be a power of 2, 32768 at most
//#define UART_BUFFER_SIZE        (1024)


/******************************************************************************
 *      Optional: uncomment to change, values shown are the defaults
 *****************************************************************************/

// Flash
//#define M_VARIANT               // IM/JM chips, which report a different ID
//#define W25Q_TRACE              // Log every flash read, write and erase

// Logging
//#define LOG_DEBUG               0       // 1 turns on log_debug()
//#define LOG_TRACE               0       // 1 turns on log_trace()
//#define LOG_BUF_SIZE            (1024)  // Longest message in bytes

// Commands sent with com_port_send_cmd()
//#define COM_PORT_TX_ATTEMPTS    (3)     // Total tries, including the first
//#define COM_PORT_TX_TIMEOUT_MS  (500)   // Wait for a response before retrying

// Filesystem, in bytes
//#define LFS_CACHE_SIZE          (1024)  // Must divide evenly into 4096
//#define LFS_LOOKAHEAD_SIZE      (1024)  // Must be a multiple of 8
//#define LFS_BLOCK_CYCLES        (500)   // Erases before moving data, for wear

// Sets the desired logfile size saved in flash
//#define FAULT_LOG_MAX_FILE_SIZE     (64 * 1024)

#ifdef __cplusplus
}
#endif

#endif	// END DISCOSTICK_CONFIG_H
