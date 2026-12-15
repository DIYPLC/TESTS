/********************************************************************************************************************
 * MODBUS_TCP_SERVER.c
 *
 * Simple Modbus TCP server
 * Modbus Slave == TCP server
 * Modbus function 3  read holding registers uint16
 * Modbus function 16 write multiple holding registers uint16
 * Learn more at: http://www.modbus.org/
 *
 * Compile: gcc -o MODBUS_TCP_SERVER MODBUS_TCP_SERVER.c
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
#include <sys/select.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>

#define MODBUS_REGISTER_MAX         65536
#define MODBUS_REGISTER_LIMIT       65535
#define MODBUS_RECV_BUFFER_SIZE     1024
#define MODBUS_BACKLOG              8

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
 * debug_test_init_registers
 ********************************************************************************************************************/

static void debug_test_init_registers(void)
{
    int i;
    for (i = 0; i < MODBUS_REGISTER_MAX; i++) {
        Register[i] = (uint16_t)i;
    }
}

/********************************************************************************************************************
 * limit
 ********************************************************************************************************************/

static int limit(int in1, int maximum, int minimum)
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
 * read_register / write_register
 ********************************************************************************************************************/

static uint16_t read_register(int register_address)
{
    int address = limit(register_address, MODBUS_REGISTER_LIMIT, 0);
    return Register[address];
}

static void write_register(int register_address, int register_value)
{
    int address = limit(register_address, MODBUS_REGISTER_LIMIT, 0);
    int value = limit(register_value, MODBUS_REGISTER_LIMIT, 0);
    Register[address] = (uint16_t)value;
}

/********************************************************************************************************************
 * two_uint8_to_uint16
 ********************************************************************************************************************/

static uint16_t two_uint8_to_uint16(uint8_t uint8_hi, uint8_t uint8_lo)
{
    uint16_t _res = (uint16_t)(((uint16_t)(uint8_hi & 0xFF) << 8) | (uint16_t)(uint8_lo & 0xFF));
    return _res;
}

/********************************************************************************************************************
 * Builds an ADU byte-by-byte. The Python code concatenates bytes in network order.
 * To keep exact byte layout, build directly into a buffer.
 ********************************************************************************************************************/

/* Error function not supported */
static int error_function_not_supported(const uint8_t *rx_adu, uint8_t *tx_adu)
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

/* Read holding registers (function 3) */
static int modbus_tcp_server_fun_3(const uint8_t *rx_adu, int len_rx, uint8_t *tx_adu)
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
            int i_stop = limit((int)rx_register_count, 127, 0);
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
                uint16_t value = read_register(address);
                put_u16_be(tx_adu, tx_len, value); /* >H */
                tx_len += 2;
                i = i + 1;
            }
            return tx_len;
        } else {
            fprintf(stderr, "[ERROR] modbus_tcp_server_fun_3()\n");
            return error_function_not_supported(rx_adu, tx_adu);
        }
    } else {
        fprintf(stderr, "[ERROR] LEN modbus_tcp_server_fun_3()\n");
        return error_function_not_supported(rx_adu, tx_adu);
    }
}

/* Write multiple holding registers (function 16) */
static int modbus_tcp_server_fun_16(const uint8_t *rx_adu, int len_rx, uint8_t *tx_adu)
{
    uint16_t rx_message_length = two_uint8_to_uint16(rx_adu[4], rx_adu[5]);
    uint16_t rx_register_count = two_uint8_to_uint16(rx_adu[10], rx_adu[11]);
    uint8_t rx_byte_count = rx_adu[12];
    int tx_len;

    if ((rx_byte_count == rx_register_count * 2) && (rx_message_length + 6 == len_rx)) { /* Correct ADU */
        uint16_t rx_transaction_id = two_uint8_to_uint16(rx_adu[0], rx_adu[1]);
        uint16_t rx_protocol_id = two_uint8_to_uint16(rx_adu[2], rx_adu[3]);
        uint8_t rx_modbus_address = rx_adu[6];
        uint8_t rx_modbus_function = rx_adu[7];
        uint16_t rx_register_address = two_uint8_to_uint16(rx_adu[8], rx_adu[9]);
        int i_stop = limit((int)rx_register_count, 127, 0);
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
            uint16_t value = two_uint8_to_uint16(rx_adu[13 + i * 2], rx_adu[14 + i * 2]);
            write_register(address, (int)value);
            i = i + 1;
        }
        return tx_len;
    } else {
        fprintf(stderr, "[ERROR] modbus_tcp_server_fun_16()\n");
        return error_function_not_supported(rx_adu, tx_adu);
    }
}

/********************************************************************************************************************
 * protocol_modbus_tcp_server
 * Returns number of bytes written into tx_adu.
 ********************************************************************************************************************/

static int protocol_modbus_tcp_server(const uint8_t *rx_adu, int len_rx, uint8_t modbus_address, uint8_t *tx_adu)
{
    uint8_t rx_modbus_address = rx_adu[6];
    uint8_t rx_modbus_function = rx_adu[7];

    if (rx_modbus_address == modbus_address) { /* Check MODBUS ADR */
        if (rx_modbus_function == 3) {
            return modbus_tcp_server_fun_3(rx_adu, len_rx, tx_adu);
        } else if (rx_modbus_function == 16) {
            return modbus_tcp_server_fun_16(rx_adu, len_rx, tx_adu);
        } else {
            fprintf(stderr, "[ERROR] FUN NUMBER\n");
            return error_function_not_supported(rx_adu, tx_adu);
        }
    } else {
        fprintf(stderr, "[ERROR] MODBUS ADR\n");
        return error_function_not_supported(rx_adu, tx_adu);
    }
}

/********************************************************************************************************************
 * task_modbus_tcp_server
 ********************************************************************************************************************/

static void task_modbus_tcp_server(const char *ip_address, int tcp_port, uint8_t modbus_address)
{
    fd_set read_fds, read_fds_all;
    int server_socket;
    int max_fd;
    struct sockaddr_in server_addr;
    int clients[64];
    int client_count = 0;
    int i;

    for (i = 0; i < 64; i++) {
        clients[i] = -1;
    }

    server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket < 0) {
        fprintf(stderr, "[ERROR] socket() %s\n", strerror(errno));
        return;
    }

    {
        int opt = 1;
        setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof(opt));
    }

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons((uint16_t)tcp_port);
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

    if (listen(server_socket, MODBUS_BACKLOG) < 0) {
        fprintf(stderr, "[ERROR] listen() %s\n", strerror(errno));
        close(server_socket);
        return;
    }

    printf("[OK] TCP server started\n");

    FD_ZERO(&read_fds_all);
    FD_SET(server_socket, &read_fds_all);
    max_fd = server_socket;

    while (1) {
        int ready;
        int n;

        read_fds = read_fds_all;
        ready = select(max_fd + 1, &read_fds, NULL, NULL, NULL);
        if (ready < 0) {
            fprintf(stderr, "[ERROR] select() %s\n", strerror(errno));
            break;
        }

        for (n = 0; n <= max_fd; n++) {
            if (FD_ISSET(n, &read_fds)) {
                if (n == server_socket) {
                    /* New connection */
                    struct sockaddr_in cli_addr;
                    socklen_t cli_len = sizeof(cli_addr);
                    int sockfd = accept(server_socket, (struct sockaddr *)&cli_addr, &cli_len);
                    if (sockfd >= 0) {
                        char ip_str[INET_ADDRSTRLEN];
                        if (client_count < 64) {
                            clients[client_count++] = sockfd;
                            FD_SET(sockfd, &read_fds_all);
                            if (sockfd > max_fd) {
                                max_fd = sockfd;
                            }
                        } else {
                            close(sockfd);
                            continue;
                        }
                        inet_ntop(AF_INET, &cli_addr.sin_addr, ip_str, sizeof(ip_str));
                        printf("[OK] Client online %s:%d\n", ip_str, (int)ntohs(cli_addr.sin_port));
                    }
                } else {
                    /* Data received from client, process it */
                    uint8_t rx_adu[MODBUS_RECV_BUFFER_SIZE];
                    uint8_t tx_adu[MODBUS_RECV_BUFFER_SIZE];
                    int rx_len = (int)recv(n, rx_adu, MODBUS_RECV_BUFFER_SIZE, 0);
                    if (rx_len > 0) {
                        int tx_len = protocol_modbus_tcp_server(rx_adu, rx_len, modbus_address, tx_adu);
                        send(n, tx_adu, (size_t)tx_len, 0);
                    } else {
                        /* client disconnected, so remove from socket list */
                        printf("[INFO] Client offline (fd=%d) recv: %s\n", n, strerror(errno));
                        close(n);
                        FD_CLR(n, &read_fds_all);
                        for (i = 0; i < client_count; i++) {
                            if (clients[i] == n) {
                                clients[i] = -1;
                                break;
                            }
                        }
                        if (n == max_fd) {
                            while (max_fd > server_socket && !FD_ISSET(max_fd, &read_fds_all)) {
                                max_fd--;
                            }
                        }
                    }
                }
            }
        }
    }

    close(server_socket);
}

int main(int argc, char *argv[])
{
    const char *ip = "0.0.0.0";
    int port = 502;
    uint8_t modbus_address = 1;

    (void)argc;
    (void)argv;

    /* debug_test_init_registers(); */
    task_modbus_tcp_server(ip, port, modbus_address);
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