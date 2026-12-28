/*
 *	com_port.h
 *
 *	Created by zuidec on 12/26/26
 */

#ifndef COM_PORT_H
#define COM_PORT_H	// BEGIN COM_PORT_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 *	Includes
 */

#include <stdint.h>
#include <stdbool.h>
#include "config_check.h"
#include "uart.h"
#include "com_packet.h"


/*
 *	Defines
 */

/*
 * Defined in discostick_config.h
 */
#ifndef COM_PORT_TX_ATTEMPTS
#define COM_PORT_TX_ATTEMPTS (3)
#endif

#ifndef COM_PORT_TX_TIMEOUT_MS
#define COM_PORT_TX_TIMEOUT_MS (500)
#endif

/*
 *	Structs, unions, etc...
 */
typedef struct com_port_t com_port_t;


typedef struct com_port_cmd_t{
    com_packet_t packet;
    uint32_t sent_time;
    uint32_t timeout_ms;
    uint8_t retries_remaining;
    uint8_t tx_attemps;
    bool is_pending;
} com_port_cmd_t;

typedef enum    {
    COM_RESP_ACK,
    COM_RESP_NACK,
    COM_RESP_REPLY
} com_response_t;

typedef struct com_port_cfg_t {
    com_addr_t addr;
    com_port_t* (*get_addr_port)(com_addr_t dest);
    com_response_t (*command_cb)(com_packet_t* cmd, com_packet_t* reply);
    void (*receive_cb)(com_packet_t* packet);
} com_port_cfg_t;

struct com_port_t   {
    uart_handle_t* uart;
    com_port_cmd_t cmd;
    com_packet_t rx_packet;
    com_packet_t tx_packet;
    const com_port_cfg_t* config;
    bool is_initialized;
};


/*
 *	Function prototypes
 */

void com_port_init(com_port_t* port, uart_handle_t* uart, const com_port_cfg_t* config);
void com_port_send(com_port_t* port, com_packet_t* packet);
void com_port_send_cmd(com_port_t *port, com_addr_t dest, cmd_type_t command, uint8_t* data, uint32_t size);
void com_port_update(com_port_t* port);


#ifdef __cplusplus
}
#endif

#endif	// END COM_PORT_H
