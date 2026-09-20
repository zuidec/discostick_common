/*
 * fault_log.c
 *
 *  Created on: Sep 18, 2026
 *      Author: zuidec
 */

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "fault_log.h"
#include "lfs_conf.h"
#include "hal_shim.h"
#include "nanoprintf.h"

#define FAULT_LOG_FLUSH_COUNT           15
#define FAULT_LOG_FLUSH_INTERVAL_MS     30000
#define FAULT_LOG_STAGING_SIZE          2048
#define FAULT_LOG_LINE_MAX              160

static char fault_log_staging[FAULT_LOG_STAGING_SIZE];
static uint32_t fault_log_staged_bytes = 0;
static uint32_t fault_log_staged_count = 0;
static uint32_t fault_log_last_flush_tick = 0;
static uint32_t fault_log_file_size = 0;
static bool fault_log_flushing = false;

void fault_log_init(void) {
    fault_log_staged_bytes = 0;
    fault_log_staged_count = 0;
    fault_log_last_flush_tick = HAL_GetTick();
    fault_log_file_size = 0;
    (void) fault_log_get_size(&fault_log_file_size);
}

void fault_log_stage(const char* level, const char* message) {
    if (fault_log_flushing) {
        // log_error()/log_warning() called back into us from an FS error
        // reported during fault_log_append(); flush() below would be a
        // no-op (re-entrancy guard) so the staging buffer won't be freed
        // up. Drop the line rather than risk an out-of-bounds write.
        return;
    }

    char line[FAULT_LOG_LINE_MAX];
    int len = npf_snprintf(line, sizeof(line), "[%010lu][%s] %s\n",
            (unsigned long) HAL_GetTick(), level, message);
    if (len < 0) {
        return;
    }
    uint32_t to_copy = ((uint32_t) len >= sizeof(line)) ? sizeof(line) - 1 : (uint32_t) len;

    if (fault_log_staged_bytes + to_copy > FAULT_LOG_STAGING_SIZE) {
        fault_log_flush();
    }
    if (fault_log_staged_bytes + to_copy > FAULT_LOG_STAGING_SIZE) {
        return; // still doesn't fit; drop rather than overflow the buffer
    }
    memcpy(&fault_log_staging[fault_log_staged_bytes], line, to_copy);
    fault_log_staged_bytes += to_copy;
    fault_log_staged_count++;
}

void fault_log_update(void) {
    if (fault_log_staged_count == 0) {
        return;
    }
    if (fault_log_staged_count >= FAULT_LOG_FLUSH_COUNT ||
            (HAL_GetTick() - fault_log_last_flush_tick) >= FAULT_LOG_FLUSH_INTERVAL_MS) {
        fault_log_flush();
    }
}

void fault_log_flush(void) {
    if (fault_log_flushing || fault_log_staged_count == 0) {
        return;
    }
    fault_log_flushing = true;

    (void) fault_log_append((const uint8_t*) fault_log_staging, fault_log_staged_bytes,
            &fault_log_file_size);

    fault_log_staged_bytes = 0;
    fault_log_staged_count = 0;
    fault_log_last_flush_tick = HAL_GetTick();

    fault_log_flushing = false;
}
