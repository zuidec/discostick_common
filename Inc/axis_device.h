/*
 *	axis_device.h
 *
 *	Created by zuidec on 12/31/26
 */

#ifndef AXIS_DEVICE_H
#define AXIS_DEVICE_H	// BEGIN AXIS_DEVICE_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 *	Includes
 */
#include <stdint.h>
#include "stepper.h"
#include "axis_control.h"
#include "com_port.h"


/*
 *	Defines
 */



/*
 *	Structs, unions, etc...
 */
typedef struct {
    axis_t axis;
    bool is_inverted;
    const char* name;
    const char* config_filename;
    volatile uint16_t* adc_raw;
    stepper_handle_t* motor; 
    axis_calibration_factors_t calibration;
    input_filter_t filter;
} axis_device_t;


/*
 *	Function prototypes
 */

bool axis_calibration_load(axis_device_t* dev);
int32_t axis_calibration_save(axis_device_t* dev,axis_calibration_factors_t* cal);
int16_t axis_device_update(axis_device_t* dev);
bool axis_device_calibration(axis_device_t* dev, void(*wait_for_ok)(uint32_t blink_ms));
com_response_t axis_device_command(axis_device_t* dev, com_packet_t* cmd, com_packet_t* reply);


#ifdef __cplusplus
}
#endif

#endif	// END AXIS_DEVICE_H
