/*
 *	axis_device.c
 *
 *	Created by zuidec on 12/31/26
 */

#include "axis_device.h"
#include "logger.h"
#include "lfs_conf.h"
#include "axis_control.h"

#define LOG_PREFIX "[axdev]"

bool axis_calibration_load(axis_device_t* dev)   {
    axis_calibration_factors_t cal = {0};
    axis_calibration_factors_t template = {0};
    bool loaded = false;

    log_info("%sLoading %s from flash...", LOG_PREFIX, dev->config_filename);
    int32_t ret = read_file(dev->config_filename, (uint8_t*)&cal, sizeof(cal));

    switch(dev->axis)   {
        case axis_thrust:
        case axis_r_brake:
        case axis_l_brake:
            template = one_way_cal_factor_template;
            break;
        case axis_pitch:
        case axis_roll:
        case axis_yaw:
            template = two_way_cal_factor_template;
            break;
        default:
            log_warning("%sSupplied axis %u not recognized!",LOG_PREFIX, dev->axis);
            return loaded;
            break;
    }
    if(ret != (int32_t)sizeof(axis_calibration_factors_t)) {
        log_warning("%sProblem opening %s with error %d",LOG_PREFIX, dev->config_filename, ret);
    }
    else if (false == verify_calibration(&cal))  {
        log_warning("%s%s failed verification, it may be corrupt.", LOG_PREFIX, dev->config_filename);
    }
    else if(cal.is_symmetric != template.is_symmetric)   {
            log_warning("%s%s is for the wrong axis",LOG_PREFIX,dev->config_filename);
     }
    else    {
        loaded = true;
    }

    if(true==loaded)    {
        dev->calibration = cal;
        log_info("%sLoaded %s: min %d, max %d, zero %d", LOG_PREFIX, dev->config_filename, cal.physical_min, cal.physical_max, cal.zero);
    }
    else    {
        log_warning("%sLoading %s failed, falling back to defaults", LOG_PREFIX, dev->config_filename);
        dev->calibration = template;
    }

    input_filter_init(&dev->filter, dev->calibration.alpha);
    return loaded;
}

int32_t axis_calibration_save(axis_device_t *dev, axis_calibration_factors_t* cal)   {

    int32_t ret = save_file(dev->config_filename, (uint8_t*)cal, sizeof(*cal));
    if(ret == sizeof(*cal))  {
        dev->calibration = *cal;
    }
    return ret;
}

int16_t axis_device_update(axis_device_t* dev)  {

    int16_t value = apply_calibration(&dev->calibration, (int16_t)*dev->adc_raw);
    if(dev->is_inverted) {
        value = dev->calibration.logical_max + dev->calibration.logical_min - value;
    }
    return (int16_t)input_filter_update(&dev->filter, (float)value);
}

static int16_t read_average(volatile uint16_t* adc) {
    int32_t sum = 0;
    for(uint8_t i = 0; i < 8; i++) {
        sum += *adc;
        HAL_Delay(5);
    }
    return (int16_t)(sum / 8);
}

bool axis_device_calibration(axis_device_t* dev, void(*wait_for_ok)(uint32_t blink_ms)) {
    bool ret = false;
    axis_calibration_factors_t cal = dev->calibration;

    log_info("%sMove axis to maximum", LOG_PREFIX);
    wait_for_ok(500);
    cal.physical_max = read_average(dev->adc_raw);
    log_info("%sCaptured maximum, move axis to minimum", LOG_PREFIX);
    wait_for_ok(150);
    cal.physical_min = read_average(dev->adc_raw);
    log_info("%sCaptured minimum", LOG_PREFIX);

    cal.is_inferred_zero = true; // no center captured, use the midpoint
    recalculate_calibration(&cal);
    if(true == verify_calibration(&cal) && axis_calibration_save(dev, &cal) == (int32_t)sizeof(cal))    {
        ret = true;
        log_info("%sNew %s calibration saved: min %d, max %d, zero %d", LOG_PREFIX, dev->name, dev->calibration.physical_min, dev->calibration.physical_max, dev->calibration.zero);
    }
    return ret;
}

com_response_t axis_device_command(axis_device_t* dev, com_packet_t* command, com_packet_t* reply)  {
    com_response_t response = COM_RESP_NACK;
    com_addr_t recv_addr = command->src_addr;
    if(command->payload[COM_PACKET_CMD_AXIS_OFFSET] != dev->axis)   {
        return COM_RESP_NACK;
    }
    switch(com_packet_get_cmd(command)) {
        case CMD_GET_POS:
            {
                uint16_t raw = dev->adc_raw[0];
                uint8_t pos[sizeof(raw) + sizeof(uint8_t)] = {0};
                pos[COM_PACKET_AXIS_OFFSET] = dev->axis;
                memcpy(&pos[COM_PACKET_DATA_OFFSET], &raw, sizeof(raw));
                com_packet_create_special(reply, recv_addr, COM_PACKET_POS, pos, sizeof(pos));
                response = COM_RESP_REPLY;
            }
            break;
        case CMD_GET_CAL:
            {
                uint8_t tmp[sizeof(axis_calibration_factors_t) + 2] = {0};
                tmp[COM_PACKET_AXIS_OFFSET] = dev->axis;
                memcpy(&tmp[COM_PACKET_DATA_OFFSET], &dev->calibration, sizeof(axis_calibration_factors_t));
                if(dev->motor==NULL)    {
                    tmp[COM_PACKET_DATA_OFFSET + sizeof(axis_calibration_factors_t)] = false;

                }
                else    {
                    tmp[COM_PACKET_DATA_OFFSET + sizeof(axis_calibration_factors_t)] = dev->motor->master_enable;
                }
                com_packet_create_special(reply, recv_addr, COM_PACKET_CAL_FACTOR, tmp, sizeof(tmp));
                response = COM_RESP_REPLY;
            }
            break;
        case CMD_SET_CAL: {
            int32_t cal_size = command->payload_length - command->padding - COM_PACKET_CAL_HEADER_SIZE;
            if(cal_size == (int32_t)sizeof(axis_calibration_factors_t) && command->payload[COM_PACKET_CMD_AXIS_OFFSET] == dev->axis) {
                axis_calibration_factors_t new_cal;
                memcpy(&new_cal, &command->payload[COM_PACKET_CMD_DATA_OFFSET], sizeof(axis_calibration_factors_t));
                if(true == verify_calibration(&new_cal) && axis_calibration_save(dev, &new_cal) >= 0) {
                    input_filter_set_alpha(&dev->filter, dev->calibration.alpha);
                    log_info("%sNew %s calibration saved: min %d, max %d, zero %d", LOG_PREFIX, dev->name, dev->calibration.physical_min, dev->calibration.physical_max, dev->calibration.zero);
                    response = COM_RESP_ACK;
                }
            }
            break;
        }
        case CMD_STEP_ON:
            if(NULL != dev->motor)  {
                stepper_master_enable(dev->motor);
                response = COM_RESP_ACK;
                log_info("%sReceived STEP_ON command, stepper enabled", LOG_PREFIX);
            }
            break;
        case CMD_STEP_OFF:
            if(NULL != dev->motor)  {
                stepper_master_disable(dev->motor);
                response = COM_RESP_ACK;
                log_info("%sReceived STEP_OFF command, stepper disabled", LOG_PREFIX);
            }
            break;
        default:
            break;// remaining commands handled per-device

    }
    return response;
}

