/*
 *	lfs_conf.h
 *	(enter file description here)
 *
 *	Created by zuidec on 01/17/26
 */

#ifndef LFS_CONF_H
#define LFS_CONF_H	// BEGIN LFS_CONF_H

/*
 *	Includes
 */
#include "config_check.h"
#include "lfs.h"
#include "w25qxx.h"


/*
 *	Defines
 */
#ifndef LFS_CACHE_SIZE
#define LFS_CACHE_SIZE 1024
#endif

#ifndef LFS_LOOKAHEAD_SIZE
#define LFS_LOOKAHEAD_SIZE 1024
#endif

#ifndef LFS_BLOCK_CYCLES
#define LFS_BLOCK_CYCLES 500
#endif

#define FAULT_LOG_ACTIVE_FILENAME   "faultlog.txt"
#define FAULT_LOG_PREV_FILENAME     "faultlog.old"

#ifndef FAULT_LOG_MAX_FILE_SIZE
#define FAULT_LOG_MAX_FILE_SIZE     (64 * 1024)
#endif


/*
 *	Structs, unions, etc...
 */

// Error codes negative to allow positive return and spaced out 
// to not interfere with littleFS or flash error codes
enum fs_error {
    FS_ERR_MNT_FAIL = -7,
    FS_ERR_OPEN_FAIL = -8,
    FS_ERR_READ_FAIL = -10,
    FS_ERR_WRITE_FAIL = -11,
    FS_ERR_CLOSE_FAIL = -13,
    FS_ERR_NO_AXIS = -15,
    FS_ERR_NO_INIT = -16

};

/*
 *  Exported variables
 */


/*
 *	Function prototypes
 */


void format_flashfs(bus_t* flash_dev);
int32_t init_flashfs(bus_t* flash_dev);

int32_t read_file(const char* filename, uint8_t* data, uint32_t size);
int32_t save_file(const char* filename, const uint8_t* data, uint32_t size);
int32_t load_calibration(uint8_t axis, uint8_t* data, uint32_t size);
int32_t save_calibration(uint8_t axis, uint8_t* data, uint32_t size);

int32_t fault_log_get_size(uint32_t* out_size);
int32_t fault_log_append(const uint8_t* data, uint32_t size, uint32_t* file_size);


#endif	// END LFS_CONF_H
