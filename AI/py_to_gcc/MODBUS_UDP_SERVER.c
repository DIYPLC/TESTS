/********************************************************************************************************************
 * MODBUS_UDP_SERVER.c
 *
 * MODBUS UDP SERVER
 * Learn more at: http://www.modbus.org/
 *
 * Compile: gcc -o MODBUS_UDP_SERVER MODBUS_UDP_SERVER.c
 ********************************************************************************************************************/

#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <stdint.h>
#include <stdbool.h>

#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define MODBUS_REGISTER_MAX         65536
#define MODBUS_REGISTER_LIMIT       65535
#define MODBUS_RECV_BUFFER_SIZE     1024

static uint16_t Register[MODBUS_REGISTER_MAX]; /* holding Register */

/********************************************************************************************************************
 * Byte order helpers (big-endian / network byte order, as Python struct '>' format)
 ********************************************************************************************************************/

static void put_u16_be(uint8_t *buf, int off, uint16_t val)
{
    buf[off + 0] = (uint8_t)((val >> 8) & 0xFF);
    buf[off + 1] = (uint8_t)(val & 0xFF);
}

static uint16_t get_u16_be(const uint8_t *buf, int off)
{
    return (uint16_t)(((uint16_t)buf[off] << 8) | (uint16_t)buf[off + 1]);
}

/********************************************************************************************************************
 * modbus_limit
 ********************************************************************************************************************/

static int modbus_limit(int in1, int maximum, int minimum)
{
    int _in = in1;
    int _out = 0;
    if (_in >= maximum) {
        _out = maximum;
    } else {
        if (_in <= minimum) {
            _out = minimum;
        } else {
            _out = _in;
        }
    }
    return _out;
}

/********************************************************************************************************************
 * modbus_read_register / modbus_write_register
 ********************************************************************************************************************/

static uint16_t modbus_read_register(int register_address)
{
    int address = modbus_limit(register_address, MODBUS_REGISTER_LIMIT, 0);
    return Register[address];
}

static void modbus_write_register(int register_address, int register_value)
{
    int address = modbus_limit(register_address, MODBUS_REGISTER_LIMIT, 0);
    int value = modbus_limit(register_value, MODBUS_REGISTER_LIMIT, 0);
    Register[address] = (uint16_t)value;
}

/********************************************************************************************************************
 * modbus_two_uint8_to_uint16
 ********************************************************************************************************************/

static uint16_t modbus_two_uint8_to_uint16(uint8_t uint8_hi, uint8_t uint8_lo)
{
    uint16_t _res = (uint16_t)(((uint16_t)(uint8_hi & 0xFF) << 8) | (uint16_t)(uint8_lo & 0xFF));
    return _res;
}

/********************************************************************************************************************
 * Error function not supported
 ********************************************************************************************************************/

static int modbus_server_fun_not_supported(const uint8_t *rx_adu, uint8_t *tx_adu)
{
    /* >BBBBBBBBB */
    tx_adu[0] = rx_adu[0];                                          /* tx_transaction_id_hi */
    tx_adu[1] = rx_adu[1];                                          /* tx_transaction_id_lo */
    tx_adu[2] = rx_adu[2];                                          /* tx_protocol_id_hi */
    tx_adu[3] = rx_adu[3];                                          /* tx_protocol_id_lo */
    tx_adu[4] = 0;                                                  /* tx_message_length_hi */
    tx_adu[5] = 3;                                                  /* tx_message_length_lo */
    tx_adu[6] = rx_adu[6];                                          /* tx_modbus_address */
    tx_adu[7] = (uint8_t)(rx_adu[7] | 0x80);                        /* tx_modbus_function | 0b10000000 */
    tx_adu[8] = 1;                                                  /* tx_error_code */
    return 9;
}

/********************************************************************************************************************
 * Read holding registers (function 3)
 ********************************************************************************************************************/

static int modbus_server_fun_3(const uint8_t *rx_adu, int len_rx, uint8_t *tx_adu)
{
    int tx_len;
    if (len_rx == 12) { /* CONST Len for uint16 */
        uint16_t rx_transaction_id = get_u16_be(rx_adu, 0);
        uint16_t rx_protocol_id = get_u16_be(rx_adu, 2);
        uint16_t rx_message_length = get_u16_be(rx_adu, 4);
        uint8_t rx_modbus_address = rx_adu[6];
        uint8_t rx_modbus_function = rx_adu[7];
        uint16_t rx_register_address = get_u16_be(rx_adu, 8);
        uint16_t rx_register_count = get_u16_be(rx_adu, 10);

        if (rx_register_count <= 127) { /* limit size */
            uint16_t tx_transaction_id = rx_transaction_id;
            uint16_t tx_protocol_id = rx_protocol_id;
            uint16_t tx_message_length = (uint16_t)((rx_register_count * 2) + 3);
            uint8_t tx_modbus_address = rx_modbus_address;
            uint8_t tx_modbus_function = rx_modbus_function;
            uint8_t tx_byte_count = (uint8_t)(rx_register_count * 2);
            int i_stop = modbus_limit((int)rx_register_count, 127, 0);
            int i;

            /* >HHHBBB */
            put_u16_be(tx_adu, 0, tx_transaction_id);
            put_u16_be(tx_adu, 2, tx_protocol_id);
            put_u16_be(tx_adu, 4, tx_message_length);
            tx_adu[6] = tx_modbus_address;
            tx_adu[7] = tx_modbus_function;
            tx_adu[8] = tx_byte_count;
            tx_len = 9;

            i = 0;
            while (i != i_stop) {
                int address = rx_register_address + i;
                uint16_t value = modbus_read_register(address);
                put_u16_be(tx_adu, tx_len, value); /* >H */
                tx_len += 2;
                i = i + 1;
            }
            return tx_len;
        } else {
            fprintf(stderr, "[ERROR] FUN3\n");
            return modbus_server_fun_not_supported(rx_adu, tx_adu);
        }
    } else {
        fprintf(stderr, "[ERROR] LEN FUN3\n");
        return modbus_server_fun_not_supported(rx_adu, tx_adu);
    }
}

/********************************************************************************************************************
 * Write multiple holding registers (function 16)
 ********************************************************************************************************************/

static int modbus_server_fun_16(const uint8_t *rx_adu, int len_rx, uint8_t *tx_adu)
{
    uint16_t rx_message_length = modbus_two_uint8_to_uint16(rx_adu[4], rx_adu[5]);
    uint16_t rx_register_count = modbus_two_uint8_to_uint16(rx_adu[10], rx_adu[11]);
    uint8_t rx_byte_count = rx_adu[12];
    int tx_len;

    if ((rx_byte_count == rx_register_count * 2) && (rx_message_length + 6 == len_rx)) { /* Correct ADU */
        uint16_t rx_transaction_id = modbus_two_uint8_to_uint16(rx_adu[0], rx_adu[1]);
        uint16_t rx_protocol_id = modbus_two_uint8_to_uint16(rx_adu[2], rx_adu[3]);
        uint8_t rx_modbus_address = rx_adu[6];
        uint8_t rx_modbus_function = rx_adu[7];
        uint16_t rx_register_address = modbus_two_uint8_to_uint16(rx_adu[8], rx_adu[9]);
        int i_stop = modbus_limit((int)rx_register_count, 127, 0);
        int i;

        /* >HHHBBHH */
        put_u16_be(tx_adu, 0, rx_transaction_id);
        put_u16_be(tx_adu, 2, rx_protocol_id);
        put_u16_be(tx_adu, 4, 6);           /* tx_message_length = 6 */
        tx_adu[6] = rx_modbus_address;
        tx_adu[7] = rx_modbus_function;
        put_u16_be(tx_adu, 8, rx_register_address);
        put_u16_be(tx_adu, 10, rx_register_count);
        tx_len = 12;

        i = 0;
        while (i != i_stop) {
            int address = rx_register_address + i;
            uint16_t value = modbus_two_uint8_to_uint16(rx_adu[13 + i * 2], rx_adu[14 + i * 2]);
            modbus_write_register(address, (int)value);
            i = i + 1;
        }
        return tx_len;
    } else {
        fprintf(stderr, "[ERROR] FUN16\n");
        return modbus_server_fun_not_supported(rx_adu, tx_adu);
    }
}

/********************************************************************************************************************
 * protocol_modbus_tcp_server
 * Returns number of bytes written into tx_adu.
 ********************************************************************************************************************/

static int modbus_server_protocol(const uint8_t *rx_adu, int len_rx, uint8_t modbus_address, uint8_t *tx_adu)
{
    uint8_t rx_modbus_address = rx_adu[6];
    uint8_t rx_modbus_function = rx_adu[7];

    if (rx_modbus_address == modbus_address) { /* Check MODBUS ADR */
        if (rx_modbus_function == 3) {
            return modbus_server_fun_3(rx_adu, len_rx, tx_adu);
        } else if (rx_modbus_function == 16) {
            return modbus_server_fun_16(rx_adu, len_rx, tx_adu);
        } else {
            fprintf(stderr, "[ERROR] MODBUS FUN NUMBER\n");
            return modbus_server_fun_not_supported(rx_adu, tx_adu);
        }
    } else {
        fprintf(stderr, "[ERROR] MODBUS ADR\n");
        return modbus_server_fun_not_supported(rx_adu, tx_adu);
    }
}

/********************************************************************************************************************
 * modbus_udp_server_start
 ********************************************************************************************************************/

static void modbus_udp_server_start(const char *ip_address, int udp_port, uint8_t modbus_address)
{
    int server_socket;
    struct sockaddr_in server_addr;

    server_socket = socket(AF_INET, SOCK_DGRAM, 0);
    if (server_socket < 0) {
        fprintf(stderr, "[ERROR] socket() %s\n", strerror(errno));
        return;
    }

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons((uint16_t)udp_port);
    if (inet_pton(AF_INET, ip_address, &server_addr.sin_addr) != 1) {
        fprintf(stderr, "[ERROR] inet_pton(%s) %s\n", ip_address, strerror(errno));
        close(server_socket);
        return;
    }

    if (bind(server_socket, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        fprintf(stderr, "[ERROR] bind() %s\n", strerror(errno));
        close(server_socket);
        return;
    }

    printf("[OK] MODBUS UDP SERVER START: %s:%d\n", ip_address, udp_port);

    while (1) {
        uint8_t rx_msg[MODBUS_RECV_BUFFER_SIZE];
        uint8_t tx_msg[MODBUS_RECV_BUFFER_SIZE];
        struct sockaddr_in from_addr;
        socklen_t from_len = sizeof(from_addr);
        ssize_t rx_len = recvfrom(server_socket, rx_msg, MODBUS_RECV_BUFFER_SIZE, 0,
                                  (struct sockaddr *)&from_addr, &from_len);
        if (rx_len > 0) {
            char ip_str[INET_ADDRSTRLEN];
            int tx_len = modbus_server_protocol(rx_msg, (int)rx_len, modbus_address, tx_msg);
            inet_ntop(AF_INET, &from_addr.sin_addr, ip_str, sizeof(ip_str));
            printf("[OK] rx: %s:%d len=%zd\n", ip_str, (int)ntohs(from_addr.sin_port), rx_len);
            sendto(server_socket, tx_msg, (size_t)tx_len, 0,
                   (struct sockaddr *)&from_addr, from_len);
            printf("[OK] tx: %s:%d len=%d\n", ip_str, (int)ntohs(from_addr.sin_port), tx_len);
        } else {
            fprintf(stderr, "[ERROR] recvfrom() %s\n", strerror(errno));
        }
    }

    close(server_socket);
}

int main(void)
{
    modbus_udp_server_start("0.0.0.0", 502, 1);
    return 0;
}

/********************************************************************************************************************
 * @COPYLEFT ALL WRONGS RESERVED :)
 * Author: VA
 * Contacts: DIY.PLC.314@gmail.com
 * Date start LIB_PLC: 2014
 * License: GNU GPL-2.0-or-later
 * https://www.gnu.org/licenses/old-licenses/gpl-2.0.html
 ********************************************************************************************************************/