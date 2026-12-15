/********************************************************************************************************************
 * MODBUS_UDP_CLIENT.c
 *
 * MODBUS UDP MASTER
 *
 * Compile: gcc -o MODBUS_UDP_CLIENT MODBUS_UDP_CLIENT.c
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

#define MODBUS_UDP_PORT_DEFAULT       502
#define MODBUS_TIMEOUT_SECONDS        1
#define MODBUS_RECV_BUFFER_SIZE       1024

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

static void put_u8(uint8_t *buf, int off, uint8_t val)
{
    buf[off] = val;
}

/********************************************************************************************************************
 * UDP socket helpers
 ********************************************************************************************************************/

static int udp_socket(const char *ip_address, int udp_port, struct sockaddr_in *addr)
{
    int sock;
    struct timeval tv;

    sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) {
        fprintf(stderr, "[ERROR] socket() %s\n", strerror(errno));
        return -1;
    }

    memset(addr, 0, sizeof(*addr));
    addr->sin_family = AF_INET;
    addr->sin_port = htons((uint16_t)udp_port);
    if (inet_pton(AF_INET, ip_address, &addr->sin_addr) != 1) {
        fprintf(stderr, "[ERROR] inet_pton(%s) %s\n", ip_address, strerror(errno));
        close(sock);
        return -1;
    }

    tv.tv_sec = MODBUS_TIMEOUT_SECONDS;
    tv.tv_usec = 0;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char *)&tv, sizeof(tv));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (const char *)&tv, sizeof(tv));

    return sock;
}

/********************************************************************************************************************
 * MODBUS UDP MASTER READ REGISTER FROM PLC
 ********************************************************************************************************************/

int modbus_udp_client_read_holding_register_uint16(const char *ip_address, int udp_port,
                                                   int modbus_address, int register_address)
{
    int sock;
    struct sockaddr_in addr;
    uint8_t tx_adu[12];
    uint8_t rx_adu[MODBUS_RECV_BUFFER_SIZE];
    uint16_t register_value = 0;

    sock = udp_socket(ip_address, udp_port, &addr);
    if (sock < 0) {
        fprintf(stderr, "[ERROR] modbus_udp_client_read_holding_register_uint16()\n");
        return 0;
    }

    /* >HHHBBHH */
    put_u16_be(tx_adu, 0, 1);               /* tx_transaction_id */
    put_u16_be(tx_adu, 2, 0);               /* tx_protocol_id */
    put_u16_be(tx_adu, 4, 6);               /* tx_message_length */
    put_u8(tx_adu, 6, (uint8_t)(modbus_address & 0xFF)); /* tx_modbus_address */
    put_u8(tx_adu, 7, 3);                   /* tx_modbus_function */
    put_u16_be(tx_adu, 8, (uint16_t)(register_address & 0xFFFF)); /* tx_register_address */
    put_u16_be(tx_adu, 10, 1);              /* tx_register_count */

    if (sendto(sock, tx_adu, 12, 0, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        fprintf(stderr, "[ERROR] modbus_udp_client_read_holding_register_uint16() %s\n", strerror(errno));
        close(sock);
        return 0;
    }

    {
        ssize_t rx_len = recvfrom(sock, rx_adu, MODBUS_RECV_BUFFER_SIZE, 0, NULL, NULL);
        if (rx_len >= 11) {
            /* >HHHBBBH */
            register_value = get_u16_be(rx_adu, 9);
        } else {
            fprintf(stderr, "[ERROR] modbus_udp_client_read_holding_register_uint16() %s\n", strerror(errno));
            close(sock);
            return 0;
        }
    }

    close(sock);
    return (int)register_value;
}

/********************************************************************************************************************
 * MODBUS UDP MASTER WRITE REGISTER TO PLC
 ********************************************************************************************************************/

void modbus_udp_client_write_multiple_holding_register_uint16(const char *ip_address, int udp_port,
                                                              int modbus_address, int register_address,
                                                              int register_value)
{
    int sock;
    struct sockaddr_in addr;
    uint8_t tx_adu[15];
    uint8_t rx_adu[MODBUS_RECV_BUFFER_SIZE];

    sock = udp_socket(ip_address, udp_port, &addr);
    if (sock < 0) {
        fprintf(stderr, "[ERROR] modbus_udp_client_write_multiple_holding_register_uint16()\n");
        return;
    }

    /* >HHHBBHHBH */
    put_u16_be(tx_adu, 0, 0);               /* tx_transaction_id */
    put_u16_be(tx_adu, 2, 0);               /* tx_protocol_id */
    put_u16_be(tx_adu, 4, 9);               /* tx_message_length */
    put_u8(tx_adu, 6, (uint8_t)(modbus_address & 0xFF)); /* tx_modbus_address */
    put_u8(tx_adu, 7, 16);                  /* tx_modbus_function */
    put_u16_be(tx_adu, 8, (uint16_t)((uint32_t)register_address & 0xFFFF)); /* tx_register_address */
    put_u16_be(tx_adu, 10, 1);              /* tx_register_count */
    put_u8(tx_adu, 12, 2);                  /* tx_byte_count */
    put_u16_be(tx_adu, 13, (uint16_t)((uint32_t)register_value & 0xFFFF)); /* tx_register_value */

    if (sendto(sock, tx_adu, 15, 0, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        fprintf(stderr, "[ERROR] modbus_udp_client_write_multiple_holding_register_uint16() %s\n", strerror(errno));
        close(sock);
        return;
    }

    /* >HHHBBHH -- read response */
    (void)recvfrom(sock, rx_adu, MODBUS_RECV_BUFFER_SIZE, 0, NULL, NULL);

    close(sock);
}

/********************************************************************************************************************
 * Unit test
 ********************************************************************************************************************/

static void __unit_test__(void)
{
    int mw0;

    printf("[OK] TEST 1\n");
    printf("[OK] modbus_udp_client_write_multiple_holding_register_uint16()\n");
    mw0 = 777;
    modbus_udp_client_write_multiple_holding_register_uint16("127.0.0.1", MODBUS_UDP_PORT_DEFAULT, 1, 0, mw0);
    printf("[OK] send mw0 = %d\n", mw0);
    printf("[OK] modbus_udp_client_read_holding_register_uint16()\n");
    mw0 = modbus_udp_client_read_holding_register_uint16("127.0.0.1", MODBUS_UDP_PORT_DEFAULT, 1, 0);
    printf("[OK] receive mw0 = %d\n", mw0);
    printf("press any key for exit...\n");
    (void)getchar();
}

int main(void)
{
    __unit_test__();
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