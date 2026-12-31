/*
 *	com_port.c
 *
 *	Created by zuidec on 12/26/26
 */

#include "com_port.h"
#include "hal_shim.h"
#include "bitutils.h"
#include "logger.h"

#define LOG_PREFIX "[comport]"

static void send_nack(com_port_t* port);
static void send_ack(com_port_t* port);
static void check_pending(com_port_t* port);
static bool receive_packet(com_port_t* port);

void com_port_init(com_port_t *port, uart_handle_t *uart, const com_port_cfg_t *config) {
    if(config==NULL||uart==NULL||port==NULL)    {
        return;
    }

    port->uart = uart;
    port->config = config;
    com_packet_clear(&port->rx_packet);
    com_packet_clear(&port->tx_packet);
    com_packet_clear(&port->cmd.packet);
    port->cmd.is_pending = false;
    port->cmd.sent_time = 0;
    port->cmd.retries_remaining = 0;
    port->cmd.timeout_ms = COM_PORT_TX_TIMEOUT_MS;
    port->cmd.tx_attemps = COM_PORT_TX_ATTEMPTS;
    port->is_initialized = true;
}

    void com_port_send(com_port_t* port, com_packet_t* packet)  {
        if(packet==NULL || port==NULL || false==port->is_initialized)    {
            return;
        }
        port->tx_packet = *packet;
        uart_write(port->uart, (uint8_t*)&port->tx_packet, u8_to_u32(port->tx_packet.packet_size));
    }

    void com_port_send_cmd(com_port_t *port, com_addr_t dest, cmd_type_t command, uint8_t* data, uint32_t size) {
        if(port==NULL || false==port->is_initialized)    {
            return;
        }
        com_packet_create_cmd(&port->cmd.packet, dest, command, data, size);
        port->cmd.retries_remaining = port->cmd.tx_attemps - 1; // This try counts as an attempt
        port->cmd.is_pending = true;
        port->cmd.sent_time = HAL_GetTick();
        uart_write(port->uart, (uint8_t*)&port->cmd.packet, u8_to_u32(port->cmd.packet.packet_size));
    }

    void com_port_update(com_port_t* port)  {
        if(port==NULL || false==port->is_initialized)    {
            return;
        }
        if(receive_packet(port)) {
            if(port->rx_packet.dest_addr == port->config->addr)    {
                com_response_t action;
                switch(port->rx_packet.packet_type)  {
                    case COM_PACKET_NORMAL:
                        if(port->config->receive_cb != NULL)    {
                            port->config->receive_cb(&port->rx_packet);
                        }
                        break;
                    case COM_PACKET_POS:
                    case COM_PACKET_CAL_FACTOR:
                    case COM_PACKET_DEVICES:
                        if(port->rx_packet.src_addr == port->cmd.packet.dest_addr)  {
                            cmd_type_t cmd = com_packet_get_cmd(&port->cmd.packet);
                            if( (port->rx_packet.packet_type == COM_PACKET_POS        && cmd == CMD_GET_POS) ||
                                (port->rx_packet.packet_type == COM_PACKET_CAL_FACTOR && cmd == CMD_GET_CAL) ||
                                (port->rx_packet.packet_type == COM_PACKET_DEVICES    && cmd == CMD_GET_DEVS))  {
                                    port->cmd.is_pending = false;
                            }
                        }
                        if(port->config->receive_cb != NULL)    {
                            port->config->receive_cb(&port->rx_packet);
                        }
                        break;
                    case COM_PACKET_CMD:
                        if(port->config->command_cb != NULL)    {
                            action = port->config->command_cb(&port->rx_packet, &port->tx_packet);
                        }
                        else    {
                            log_warning("%scommand_cb is NULL for addr: 0x%02X", LOG_PREFIX, port->rx_packet.dest_addr);
                            action = COM_RESP_NACK; // NACK if commands cant be handled
                        }

                        if(COM_RESP_ACK == action)  {
                            send_ack(port);
                        }
                        else if (COM_RESP_NACK == action) {
                            send_nack(port);
                        }
                        else if (COM_RESP_REPLY == action) {
                            com_port_send(port, &port->tx_packet);
                        }
                        else    {
                            // Shouldnt happen
                            log_warning("%sUnknown COM_RESP: 0x%02X", LOG_PREFIX, (uint8_t)action);
                        }
                        break;
                    case COM_PACKET_ACK:
                        if(port->rx_packet.src_addr == port->cmd.packet.dest_addr)  {
                            cmd_type_t cmd = com_packet_get_cmd(&port->cmd.packet);
                            if(cmd == CMD_SET_CAL || 
                               cmd == CMD_STEP_OFF || 
                               cmd == CMD_STEP_ON || 
                               cmd == CMD_SET_ALPHA || 
                               cmd == CMD_CDR_DS ||
                               cmd == CMD_CDR_EN)  
                            {
                                if(port->cmd.is_pending)    {
                                    port->cmd.is_pending = false;     // replaces the existing line
                                    if(port->config->receive_cb != NULL)    {
                                        port->config->receive_cb(&port->rx_packet);
                                    }
                                }
                            }
                        }
                    break;
                case COM_PACKET_NACK:
                    if(port->rx_packet.src_addr == port->cmd.packet.dest_addr)  {
                        if(port->cmd.is_pending)    {
                            port->cmd.is_pending = false;     // replaces the existing line
                            log_warning("%sCommand 0x%02X to 0x%02X failed with NACK", LOG_PREFIX, com_packet_get_cmd(&port->cmd.packet), port->cmd.packet.dest_addr);
                            if(port->config->receive_cb != NULL)    {
                                port->config->receive_cb(&port->rx_packet);
                            }
                        }
                    }
                    break;
                case COM_PACKET_FALSE:
                case COM_PACKET_TIMEOUT:
                case COM_PACKET_BAD_CRC:
                case COM_PACKET_NOINIT:
                    // Should never happen
                    log_warning("%sUnexpected packet type within com_port_update()!", LOG_PREFIX);
                    break;
                default:
                    break;
            }
        }
        else {
            port->tx_packet = port->rx_packet;
            if(NULL!=port->config->get_addr_port)   {
                com_port_send(port->config->get_addr_port(port->tx_packet.dest_addr),&port->tx_packet );
            }
            else    {
                log_warning("%sget_addr_port is NULL for addr: 0x%02X", LOG_PREFIX, port->tx_packet.dest_addr);
            }
        }
    }
    check_pending(port);
}

static bool receive_packet(com_port_t* port)    {
    if(port==NULL || false==port->is_initialized)    {
        return false;
    }
    if(uart_update(port->uart) != UART_RX_FAIL && port->uart->unread_bytes > 0)	{
        uint8_t temp[UART_BUFFER_SIZE] = {0};
        uint32_t bytes_read =  fifo_peek_continuous(&port->uart->rx_fifo, temp, port->uart->unread_bytes, sizeof(temp));
        com_packet_result_t result = com_packet_parse(&port->rx_packet,temp,bytes_read);
        if(false==com_packet_is_valid_type(result.type))	{
        	return false;
        }
        fifo_push_read_index(&port->uart->rx_fifo, result.bytes_consumed);
        return true;
    }
    return false;

}

static void send_nack(com_port_t* port) {
    if(port==NULL || false==port->is_initialized)    {
        return;
    }
   com_packet_create_special(&port->tx_packet, port->rx_packet.src_addr, COM_PACKET_NACK, 0, 0); 
   com_port_send(port, &port->tx_packet);
}

static void send_ack(com_port_t* port)  {
    if(port==NULL || false==port->is_initialized)    {
        return;
    }
   com_packet_create_special(&port->tx_packet, port->rx_packet.src_addr, COM_PACKET_ACK, 0, 0); 
   com_port_send(port, &port->tx_packet);
}

static void check_pending(com_port_t* port) {
    if(port==NULL || false==port->is_initialized)    {
        return;
    }
    if(false==port->cmd.is_pending || HAL_GetTick() - port->cmd.sent_time < port->cmd.timeout_ms)    {
        return;
    }
    else if(port->cmd.retries_remaining == 0  ) {
        port->cmd.is_pending = false;
        log_warning("%sCommand 0x%02X failed, no response from 0x%02X", LOG_PREFIX, com_packet_get_cmd(&port->cmd.packet), port->cmd.packet.dest_addr);
        if(port->config->receive_cb != NULL)    {
            com_packet_clear(&port->rx_packet);
            port->rx_packet.packet_type = COM_PACKET_TIMEOUT;
            port->rx_packet.src_addr = port->cmd.packet.dest_addr;
            port->config->receive_cb(&port->rx_packet);
        }
        return;
    }
    port->cmd.retries_remaining--;
    port->cmd.sent_time = HAL_GetTick();
    uart_write(port->uart, (uint8_t*)&port->cmd.packet, u8_to_u32(port->cmd.packet.packet_size));
}
