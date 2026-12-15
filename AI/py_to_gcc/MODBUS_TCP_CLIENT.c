/********************************************************************************************************************
 * MODBUS_TCP_CLIENT.c
 *
 * Simple MODBUS TCP client
 * MODBUS Master == TCP client
 * MODBUS function 3  read holding registers uint16
 * MODBUS function 16 write multiple holding registers uint16
 * MODBUS function 6  write single register
 * MODBUS function 4  read one input register
 * Learn more at: http://www.modbus.org/
 *
 * Compile: gcc -o MODBUS_TCP_CLIENT MODBUS_TCP_CLIENT.c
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
#include <netinet/tcp.h>
#include <arpa/inet.h>

#define MODBUS_TCP_PORT_DEFAULT         502
#define MODBUS_TIMEOUT_SECONDS          1
#define MODBUS_RECV_BUFFER_SIZE         1500
#define MODBUS_REGISTER_COUNT_MAX       65536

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

/* Print ADU in hex, like Python print(bytes) */
static void print_adu(const uint8_t *buf, int len)
{
    int i;
    printf("b'");
    for (i = 0; i < len; i++) {
        printf("\\x%02x", (unsigned int)buf[i]);
    }
    printf("'\n");
}

/********************************************************************************************************************
 * Socket helpers
 ********************************************************************************************************************/

static int tcp_connect(const char *ip_address, int tcp_port)
{
    int sock;
    struct sockaddr_in addr;
    struct timeval tv;

    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        fprintf(stderr, "[ERROR] socket() %s\n", strerror(errno));
        return -1;
    }

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)tcp_port);
    if (inet_pton(AF_INET, ip_address, &addr.sin_addr) != 1) {
        fprintf(stderr, "[ERROR] inet_pton(%s) %s\n", ip_address, strerror(errno));
        close(sock);
        return -1;
    }

    if (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        fprintf(stderr, "[ERROR] connect() %s\n", strerror(errno));
        close(sock);
        return -1;
    }

    tv.tv_sec = MODBUS_TIMEOUT_SECONDS;
    tv.tv_usec = 0;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char *)&tv, sizeof(tv));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (const char *)&tv, sizeof(tv));

    return sock;
}

/* Receive exactly `want` bytes. Returns number of bytes received, or -1 on error/timeout. */
static int recv_exact(int sock, uint8_t *buf, int want)
{
    int total = 0;
    int got;

    if (want == 0) {
        return 0;
    }

    while (total < want) {
        got = (int)recv(sock, buf + total, (size_t)(want - total), 0);
        if (got <= 0) {
            return -1;
        }
        total += got;
    }
    return total;
}

/* Send all bytes. Returns bytes sent, or -1 on error. */
static int send_all(int sock, const uint8_t *buf, int len)
{
    int total = 0;
    int sent;

    while (total < len) {
        sent = (int)send(sock, buf + total, (size_t)(len - total), 0);
        if (sent < 0) {
            return -1;
        }
        total += sent;
    }
    return total;
}

/********************************************************************************************************************
 * MODBUS TCP master read holding register uint16 from PLC
 ********************************************************************************************************************/

int modbus_tcp_client_read_holding_register_uint16(const char *ip_address, int tcp_port,
                                                   int modbus_address, int register_address)
{
    int sock;
    uint8_t tx_adu[12];
    uint8_t rx_adu[MODBUS_RECV_BUFFER_SIZE];
    int rx_len;
    uint16_t register_value = 0;
    int error = 0;

    sock = tcp_connect(ip_address, tcp_port);
    if (sock < 0) {
        fprintf(stderr, "[ERROR] modbus_tcp_client_read_holding_register_uint16()\n");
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

    if (send_all(sock, tx_adu, 12) < 0) {
        fprintf(stderr, "[ERROR] modbus_tcp_client_read_holding_register_uint16() %s\n", strerror(errno));
        close(sock);
        return 0;
    }

    rx_len = recv_exact(sock, rx_adu, 11);
    if (rx_len < 0) {
        error = 1;
    }

    if (!error && rx_len == 11) {
        register_value = get_u16_be(rx_adu, 9); /* >HHHBBBH value */
    } else {
        fprintf(stderr, "[ERROR] modbus_tcp_client_read_holding_register_uint16()\n");
        error = 1;
    }

    close(sock);
    (void)error;
    return (int)register_value;
}

/********************************************************************************************************************
 * MODBUS TCP master write holding register uint16 to PLC
 ********************************************************************************************************************/

void modbus_tcp_client_write_multiple_holding_register_uint16(const char *ip_address, int tcp_port,
                                                              int modbus_address, int register_address,
                                                              int register_value)
{
    int sock;
    uint8_t tx_adu[15];
    uint8_t rx_adu[MODBUS_RECV_BUFFER_SIZE];

    sock = tcp_connect(ip_address, tcp_port);
    if (sock < 0) {
        fprintf(stderr, "[ERROR] modbus_tcp_client_write_multiple_holding_register_uint16()\n");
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

    if (send_all(sock, tx_adu, 15) < 0) {
        fprintf(stderr, "[ERROR] modbus_tcp_client_write_multiple_holding_register_uint16() %s\n", strerror(errno));
        close(sock);
        return;
    }

    /* >HHHBBHH */
    (void)recv_exact(sock, rx_adu, 12);

    close(sock);
}

/********************************************************************************************************************
 * MODBUS TCP master read input register int16 from PLC
 ********************************************************************************************************************/

int modbus_tcp_client_read_input_register_int16(const char *ip_address, int tcp_port,
                                                int modbus_address, int register_address)
{
    int sock;
    int16_t register_value = 0;
    uint8_t tx_adu[12];
    uint8_t rx_adu[MODBUS_RECV_BUFFER_SIZE];
    int rx_len;

    sock = tcp_connect(ip_address, tcp_port);
    if (sock < 0) {
        fprintf(stderr, "[ERROR] modbus_tcp_client_read_input_register_int16()\n");
        return 0;
    }

    /* >HHHBBHH */
    put_u16_be(tx_adu, 0, 1);
    put_u16_be(tx_adu, 2, 0);
    put_u16_be(tx_adu, 4, 6);
    put_u8(tx_adu, 6, (uint8_t)(modbus_address & 0xFF));
    put_u8(tx_adu, 7, 4);
    put_u16_be(tx_adu, 8, (uint16_t)(register_address & 0xFFFF));
    put_u16_be(tx_adu, 10, 1);

    if (send_all(sock, tx_adu, 12) < 0) {
        fprintf(stderr, "[ERROR] modbus_tcp_client_read_input_register_int16() %s\n", strerror(errno));
        close(sock);
        return 0;
    }

    rx_len = recv_exact(sock, rx_adu, 11);
    if (rx_len == 11) {
        /* >HHHBBBh value is signed int16 */
        register_value = (int16_t)get_u16_be(rx_adu, 9);
    } else {
        fprintf(stderr, "[ERROR] modbus_tcp_client_read_input_register_int16() %s\n", strerror(errno));
        close(sock);
        return 0;
    }

    close(sock);
    return (int)register_value;
}

/********************************************************************************************************************
 * MODBUS TCP master read input register uint16 from PLC
 ********************************************************************************************************************/

int modbus_tcp_client_read_input_register_uint16(const char *ip_address, int tcp_port,
                                                 int modbus_address, int register_address)
{
    int sock;
    uint16_t register_value = 0;
    uint8_t tx_adu[12];
    uint8_t rx_adu[MODBUS_RECV_BUFFER_SIZE];
    int rx_len;

    sock = tcp_connect(ip_address, tcp_port);
    if (sock < 0) {
        fprintf(stderr, "[ERROR] modbus_tcp_client_read_input_register_uint16()\n");
        return 0;
    }

    /* >HHHBBHH */
    put_u16_be(tx_adu, 0, 1);
    put_u16_be(tx_adu, 2, 0);
    put_u16_be(tx_adu, 4, 6);
    put_u8(tx_adu, 6, (uint8_t)(modbus_address & 0xFF));
    put_u8(tx_adu, 7, 4);
    put_u16_be(tx_adu, 8, (uint16_t)(register_address & 0xFFFF));
    put_u16_be(tx_adu, 10, 1);

    if (send_all(sock, tx_adu, 12) < 0) {
        fprintf(stderr, "[ERROR] modbus_tcp_client_read_input_register_uint16() %s\n", strerror(errno));
        close(sock);
        return 0;
    }

    rx_len = recv_exact(sock, rx_adu, 11);
    if (rx_len == 11) {
        register_value = get_u16_be(rx_adu, 9);
    } else {
        fprintf(stderr, "[ERROR] modbus_tcp_client_read_input_register_uint16() %s\n", strerror(errno));
        close(sock);
        return 0;
    }

    close(sock);
    return (int)register_value;
}

/********************************************************************************************************************
 * class ModbusTcpMaster
 ********************************************************************************************************************/

typedef struct {
    uint16_t MW[MODBUS_REGISTER_COUNT_MAX]; /* MW[0]...MW[65535] uint16 */
    uint16_t Transaction_counter;
    int client_socket;
    bool connected;
} ModbusTcpMaster;

static void modbus_tcp_master_init(ModbusTcpMaster *self)
{
    int i;
    for (i = 0; i < MODBUS_REGISTER_COUNT_MAX; i++) {
        self->MW[i] = 0;
    }
    self->Transaction_counter = 0;
    self->client_socket = -1;
    self->connected = false;
}

static void start_tcp_client(ModbusTcpMaster *self, const char *ip_address, int tcp_port)
{
    if (self->client_socket >= 0) {
        close(self->client_socket);
        self->client_socket = -1;
        self->connected = false;
    }

    self->client_socket = tcp_connect(ip_address, tcp_port);
    if (self->client_socket < 0) {
        fprintf(stderr, "[ERROR] client_socket.connect()\n");
        self->connected = false;
        return;
    }
    self->connected = true;
}

static void modbus_tcp_master_close(ModbusTcpMaster *self)
{
    if (self->client_socket >= 0) {
        close(self->client_socket);
        self->client_socket = -1;
    }
    self->connected = false;
}

static uint16_t get_mw(const ModbusTcpMaster *self, int mw_address)
{
    return self->MW[(mw_address & 0xFFFF)];
}

static void set_mw(ModbusTcpMaster *self, int mw_address, int mw_value)
{
    self->MW[(mw_address & 0xFFFF)] = (uint16_t)(mw_value & 0xFFFF);
}

static uint16_t read_holding_register_uint16(ModbusTcpMaster *self, int modbus_address, int register_address)
{
    uint8_t tx_adu[12];
    uint8_t rx_adu[MODBUS_RECV_BUFFER_SIZE];
    int rx_len;
    uint16_t register_value = 0;
    int error = 0;
    uint16_t tx_transaction_id, tx_protocol_id, tx_message_length;
    uint8_t tx_modbus_address, tx_modbus_function;
    uint16_t tx_register_address, tx_register_count;

    self->Transaction_counter = (uint16_t)(self->Transaction_counter + 1);
    tx_transaction_id = self->Transaction_counter;
    tx_protocol_id = 0;
    tx_message_length = 6;
    tx_modbus_address = (uint8_t)(modbus_address & 0xFF);
    tx_modbus_function = 3;
    tx_register_address = (uint16_t)(register_address & 0xFFFF);
    tx_register_count = 1;

    /* >HHHBBHH */
    put_u16_be(tx_adu, 0, tx_transaction_id);
    put_u16_be(tx_adu, 2, tx_protocol_id);
    put_u16_be(tx_adu, 4, tx_message_length);
    put_u8(tx_adu, 6, tx_modbus_address);
    put_u8(tx_adu, 7, tx_modbus_function);
    put_u16_be(tx_adu, 8, tx_register_address);
    put_u16_be(tx_adu, 10, tx_register_count);

    if (send_all(self->client_socket, tx_adu, 12) < 0) {
        fprintf(stderr, "[ERROR] read holding register\n");
        print_adu(tx_adu, 12);
        return 0;
    }

    rx_len = recv_exact(self->client_socket, rx_adu, 11); /* 11 byte OK */
    error = (rx_len != 11);
    if (!error) {
        uint16_t rx_transaction_id, rx_protocol_id, rx_message_length;
        uint8_t rx_modbus_address, rx_modbus_function, rx_byte_count;
        rx_transaction_id = get_u16_be(rx_adu, 0);
        rx_protocol_id = get_u16_be(rx_adu, 2);
        rx_message_length = get_u16_be(rx_adu, 4);
        rx_modbus_address = rx_adu[6];
        rx_modbus_function = rx_adu[7];
        rx_byte_count = rx_adu[8];
        error = error || (rx_transaction_id != tx_transaction_id);
        error = error || (rx_protocol_id != tx_protocol_id);
        error = error || (rx_message_length != tx_register_count * 2 + 3);
        error = error || (rx_modbus_address != tx_modbus_address);
        error = error || (rx_modbus_function != tx_modbus_function);
        error = error || (rx_byte_count != tx_register_count * 2);
        if (!error) {
            register_value = get_u16_be(rx_adu, 9);
        } else {
            fprintf(stderr, "[ERROR] read holding register\n");
            print_adu(tx_adu, 12);
            print_adu(rx_adu, rx_len);
            register_value = 0;
        }
    } else {
        fprintf(stderr, "[ERROR] read holding register\n");
        print_adu(tx_adu, 12);
        print_adu(rx_adu, rx_len);
        register_value = 0;
    }
    return register_value;
}

static float read_holding_register_float32(ModbusTcpMaster *self, int modbus_address, int register_address)
{
    uint8_t tx_adu[12];
    uint8_t rx_adu[MODBUS_RECV_BUFFER_SIZE];
    int rx_len;
    float register_value = 0.0f;
    int error = 0;
    uint16_t tx_transaction_id, tx_protocol_id, tx_message_length;
    uint8_t tx_modbus_address, tx_modbus_function;
    uint16_t tx_register_address, tx_register_count;
    uint32_t bits;

    self->Transaction_counter = (uint16_t)(self->Transaction_counter + 1);
    tx_transaction_id = self->Transaction_counter;
    tx_protocol_id = 0;
    tx_message_length = 6;
    tx_modbus_address = (uint8_t)(modbus_address & 0xFF);
    tx_modbus_function = 3;
    tx_register_address = (uint16_t)(register_address & 0xFFFF);
    tx_register_count = 2;

    /* >HHHBBHH */
    put_u16_be(tx_adu, 0, tx_transaction_id);
    put_u16_be(tx_adu, 2, tx_protocol_id);
    put_u16_be(tx_adu, 4, tx_message_length);
    put_u8(tx_adu, 6, tx_modbus_address);
    put_u8(tx_adu, 7, tx_modbus_function);
    put_u16_be(tx_adu, 8, tx_register_address);
    put_u16_be(tx_adu, 10, tx_register_count);

    if (send_all(self->client_socket, tx_adu, 12) < 0) {
        fprintf(stderr, "[ERROR] read holding register\n");
        print_adu(tx_adu, 12);
        return 0.0f;
    }

    rx_len = recv_exact(self->client_socket, rx_adu, 13); /* 13 byte OK */
    error = (rx_len != 13);
    if (!error) {
        uint16_t rx_transaction_id, rx_protocol_id, rx_message_length;
        uint8_t rx_modbus_address, rx_modbus_function, rx_byte_count;
        uint16_t rx_register_value1, rx_register_value2;
        /* >HHHBBBHH */
        rx_transaction_id = get_u16_be(rx_adu, 0);
        rx_protocol_id = get_u16_be(rx_adu, 2);
        rx_message_length = get_u16_be(rx_adu, 4);
        rx_modbus_address = rx_adu[6];
        rx_modbus_function = rx_adu[7];
        rx_byte_count = rx_adu[8];
        rx_register_value1 = get_u16_be(rx_adu, 9);
        rx_register_value2 = get_u16_be(rx_adu, 11);
        error = error || (rx_transaction_id != tx_transaction_id);
        error = error || (rx_protocol_id != tx_protocol_id);
        error = error || (rx_message_length != tx_register_count * 2 + 3);
        error = error || (rx_modbus_address != tx_modbus_address);
        error = error || (rx_modbus_function != tx_modbus_function);
        error = error || (rx_byte_count != tx_register_count * 2);
        if (!error) {
            /* decode_float32 = struct.unpack(">f", struct.pack(">HH", value2, value1)) */
            bits = ((uint32_t)rx_register_value2 << 16) | (uint32_t)rx_register_value1;
            memcpy(&register_value, &bits, sizeof(bits));
        } else {
            fprintf(stderr, "[ERROR] read holding register\n");
            print_adu(tx_adu, 12);
            print_adu(rx_adu, rx_len);
            register_value = 0.0f;
        }
    } else {
        fprintf(stderr, "[ERROR] read holding register\n");
        print_adu(tx_adu, 12);
        print_adu(rx_adu, rx_len);
        register_value = 0.0f;
    }
    return register_value;
}

static bool write_multiple_holding_register_uint16(ModbusTcpMaster *self, int modbus_address,
                                                   int register_address, int register_value)
{
    uint8_t tx_adu[15];
    uint8_t rx_adu[MODBUS_RECV_BUFFER_SIZE];
    int rx_len;
    int error = 0;
    uint16_t tx_transaction_id, tx_protocol_id, tx_message_length;
    uint8_t tx_modbus_address, tx_modbus_function;
    uint16_t tx_register_address, tx_register_count;
    uint8_t tx_byte_count;
    uint16_t tx_register_value;

    self->Transaction_counter = (uint16_t)(self->Transaction_counter + 1);
    tx_transaction_id = self->Transaction_counter;
    tx_protocol_id = 0;
    tx_message_length = 9;
    tx_modbus_address = (uint8_t)(modbus_address & 0xFF);
    tx_modbus_function = 16;
    tx_register_address = (uint16_t)(register_address & 0xFFFF);
    tx_register_count = 1;
    tx_byte_count = 2;
    tx_register_value = (uint16_t)(register_value & 0xFFFF);

    /* >HHHBBHHBH */
    put_u16_be(tx_adu, 0, tx_transaction_id);
    put_u16_be(tx_adu, 2, tx_protocol_id);
    put_u16_be(tx_adu, 4, tx_message_length);
    put_u8(tx_adu, 6, tx_modbus_address);
    put_u8(tx_adu, 7, tx_modbus_function);
    put_u16_be(tx_adu, 8, tx_register_address);
    put_u16_be(tx_adu, 10, tx_register_count);
    put_u8(tx_adu, 12, tx_byte_count);
    put_u16_be(tx_adu, 13, tx_register_value);

    if (send_all(self->client_socket, tx_adu, 15) < 0) {
        fprintf(stderr, "[ERROR] write multiple holding register\n");
        print_adu(tx_adu, 15);
        return true;
    }

    rx_len = recv_exact(self->client_socket, rx_adu, 12); /* 12 byte OK */
    error = (rx_len != 12);
    if (!error) {
        uint16_t rx_transaction_id, rx_protocol_id, rx_message_length;
        uint8_t rx_modbus_address, rx_modbus_function;
        uint16_t rx_register_address, rx_register_count;
        /* >HHHBBHH */
        rx_transaction_id = get_u16_be(rx_adu, 0);
        rx_protocol_id = get_u16_be(rx_adu, 2);
        rx_message_length = get_u16_be(rx_adu, 4);
        rx_modbus_address = rx_adu[6];
        rx_modbus_function = rx_adu[7];
        rx_register_address = get_u16_be(rx_adu, 8);
        rx_register_count = get_u16_be(rx_adu, 10);
        error = error || (rx_transaction_id != tx_transaction_id);
        error = error || (rx_protocol_id != tx_protocol_id);
        error = error || (rx_message_length != 6);
        error = error || (rx_modbus_address != tx_modbus_address);
        error = error || (rx_modbus_function != tx_modbus_function);
        error = error || (rx_register_count != tx_register_count);
        if (error) {
            fprintf(stderr, "[ERROR] write multiple holding register\n");
            print_adu(tx_adu, 15);
            print_adu(rx_adu, rx_len);
        }
    } else {
        fprintf(stderr, "[ERROR] write multiple holding register\n");
        print_adu(tx_adu, 15);
        print_adu(rx_adu, rx_len);
        error = 1;
    }
    return (bool)error;
}

static bool write_multiple_holding_register_float32(ModbusTcpMaster *self, int modbus_address,
                                                    int register_address, float register_value)
{
    uint8_t tx_adu[19];
    uint8_t rx_adu[MODBUS_RECV_BUFFER_SIZE];
    int rx_len;
    int error = 0;
    uint16_t tx_transaction_id, tx_protocol_id, tx_message_length;
    uint8_t tx_modbus_address, tx_modbus_function;
    uint16_t tx_register_address, tx_register_count;
    uint8_t tx_byte_count;
    uint16_t tx_register_value1, tx_register_value2;
    uint32_t fbits;
    uint8_t fb[4];
    int i;

    self->Transaction_counter = (uint16_t)(self->Transaction_counter + 1);
    tx_transaction_id = self->Transaction_counter;
    tx_protocol_id = 0;
    tx_message_length = 11;
    tx_modbus_address = (uint8_t)(modbus_address & 0xFF);
    tx_modbus_function = 16;
    tx_register_address = (uint16_t)(register_address & 0xFFFF);
    tx_register_count = 2;
    tx_byte_count = 4;

    /* (tx_register_value2, tx_register_value1) = struct.unpack(">HH", struct.pack(">f", value)) */
    memcpy(&fbits, &register_value, sizeof(fbits));
    /* convert host order uint32 to big-endian bytes */
    fb[0] = (uint8_t)((fbits >> 24) & 0xFF);
    fb[1] = (uint8_t)((fbits >> 16) & 0xFF);
    fb[2] = (uint8_t)((fbits >> 8) & 0xFF);
    fb[3] = (uint8_t)(fbits & 0xFF);
    tx_register_value2 = (uint16_t)(((uint16_t)fb[0] << 8) | (uint16_t)fb[1]);
    tx_register_value1 = (uint16_t)(((uint16_t)fb[2] << 8) | (uint16_t)fb[3]);

    /* >HHHBBHHBHH */
    put_u16_be(tx_adu, 0, tx_transaction_id);
    put_u16_be(tx_adu, 2, tx_protocol_id);
    put_u16_be(tx_adu, 4, tx_message_length);
    put_u8(tx_adu, 6, tx_modbus_address);
    put_u8(tx_adu, 7, tx_modbus_function);
    put_u16_be(tx_adu, 8, tx_register_address);
    put_u16_be(tx_adu, 10, tx_register_count);
    put_u8(tx_adu, 12, tx_byte_count);
    put_u16_be(tx_adu, 13, tx_register_value1);
    put_u16_be(tx_adu, 15, tx_register_value2);
    (void)i;

    if (send_all(self->client_socket, tx_adu, 19) < 0) {
        fprintf(stderr, "[ERROR] write multiple holding register\n");
        print_adu(tx_adu, 19);
        return true;
    }

    rx_len = recv_exact(self->client_socket, rx_adu, 12); /* 12 byte OK */
    error = (rx_len != 12);
    if (!error) {
        uint16_t rx_transaction_id, rx_protocol_id, rx_message_length;
        uint8_t rx_modbus_address, rx_modbus_function;
        uint16_t rx_register_address, rx_register_count;
        rx_transaction_id = get_u16_be(rx_adu, 0);
        rx_protocol_id = get_u16_be(rx_adu, 2);
        rx_message_length = get_u16_be(rx_adu, 4);
        rx_modbus_address = rx_adu[6];
        rx_modbus_function = rx_adu[7];
        rx_register_address = get_u16_be(rx_adu, 8);
        rx_register_count = get_u16_be(rx_adu, 10);
        error = error || (rx_transaction_id != tx_transaction_id);
        error = error || (rx_protocol_id != tx_protocol_id);
        error = error || (rx_message_length != 6);
        error = error || (rx_modbus_address != tx_modbus_address);
        error = error || (rx_modbus_function != tx_modbus_function);
        error = error || (rx_register_count != tx_register_count);
        if (error) {
            fprintf(stderr, "[ERROR] write multiple holding register\n");
            print_adu(tx_adu, 19);
            print_adu(rx_adu, rx_len);
        }
    } else {
        fprintf(stderr, "[ERROR] write multiple holding register\n");
        print_adu(tx_adu, 19);
        print_adu(rx_adu, rx_len);
        error = 1;
    }
    return (bool)error;
}

static bool write_single_register(ModbusTcpMaster *self, int modbus_address, int register_address, int register_value)
{
    uint8_t tx_mbap[7];
    uint8_t tx_pdu[5];
    uint8_t tx_adu[12];
    uint8_t rx_adu[MODBUS_RECV_BUFFER_SIZE];
    int rx_len;
    int error = 0;
    uint16_t tx_transaction_id, tx_protocol_id, tx_message_length;
    uint8_t tx_modbus_address, tx_modbus_function;
    uint16_t tx_register_address, tx_register_value;

    self->Transaction_counter = (uint16_t)(self->Transaction_counter + 1);
    tx_transaction_id = self->Transaction_counter;
    tx_protocol_id = 0;
    tx_message_length = 6;
    tx_modbus_address = (uint8_t)(modbus_address & 0xFF);
    tx_modbus_function = 6;
    tx_register_address = (uint16_t)(register_address & 0xFFFF);
    tx_register_value = (uint16_t)(register_value & 0xFFFF);

    /* tx_mbap = struct.pack(">HHHB", ...) */
    put_u16_be(tx_mbap, 0, tx_transaction_id);
    put_u16_be(tx_mbap, 2, tx_protocol_id);
    put_u16_be(tx_mbap, 4, tx_message_length);
    put_u8(tx_mbap, 6, tx_modbus_address);
    /* tx_pdu = struct.pack(">BHH", ...) */
    put_u8(tx_pdu, 0, tx_modbus_function);
    put_u16_be(tx_pdu, 1, tx_register_address);
    put_u16_be(tx_pdu, 3, tx_register_value);

    memcpy(tx_adu, tx_mbap, 7);
    memcpy(tx_adu + 7, tx_pdu, 5);

    if (send_all(self->client_socket, tx_adu, 12) < 0) {
        fprintf(stderr, "[ERROR] write single register\n");
        print_adu(tx_adu, 12);
        return true;
    }

    rx_len = recv_exact(self->client_socket, rx_adu, 12); /* 12 byte OK */
    error = (rx_len != 12);
    if (!error) {
        error = (memcmp(rx_adu, tx_adu, 12) != 0); /* rx_adu != tx_adu */
        if (error) {
            fprintf(stderr, "[ERROR] write single register\n");
            print_adu(tx_adu, 12);
            print_adu(rx_adu, rx_len);
        }
    } else {
        fprintf(stderr, "[ERROR] write single register\n");
        print_adu(tx_adu, 12);
        print_adu(rx_adu, rx_len);
        error = 1;
    }
    return (bool)error;
}

static void read_holding_registers(ModbusTcpMaster *self, int modbus_address, int register_address, int register_count)
{
    uint8_t tx_mbap[7];
    uint8_t tx_pdu[5];
    uint8_t tx_adu[12];
    uint8_t rx_adu[MODBUS_RECV_BUFFER_SIZE];
    int rx_len;
    int error = 0;
    uint16_t tx_transaction_id, tx_protocol_id, tx_message_length;
    uint8_t tx_modbus_address, tx_modbus_function;
    uint16_t tx_register_address;
    uint8_t tx_register_count;
    int expected_len;

    self->Transaction_counter = (uint16_t)(self->Transaction_counter + 1);
    tx_transaction_id = self->Transaction_counter;
    tx_protocol_id = 0;
    tx_message_length = 6;
    tx_modbus_address = (uint8_t)(modbus_address & 0xFF);
    tx_modbus_function = 3;
    tx_register_address = (uint16_t)(register_address & 0xFFFF);
    tx_register_count = (uint8_t)((uint32_t)register_count & 0xFF); /* 1...127 Maximum */

    /* tx_mbap = struct.pack(">HHHB", ...) */
    put_u16_be(tx_mbap, 0, tx_transaction_id);
    put_u16_be(tx_mbap, 2, tx_protocol_id);
    put_u16_be(tx_mbap, 4, tx_message_length);
    put_u8(tx_mbap, 6, tx_modbus_address);
    /* tx_pdu = struct.pack(">BHH", ...) */
    put_u8(tx_pdu, 0, tx_modbus_function);
    put_u16_be(tx_pdu, 1, tx_register_address);
    put_u16_be(tx_pdu, 3, tx_register_count);

    memcpy(tx_adu, tx_mbap, 7);
    memcpy(tx_adu + 7, tx_pdu, 5);

    if (send_all(self->client_socket, tx_adu, 12) < 0) {
        fprintf(stderr, "[ERROR] read holding register\n");
        return;
    }

    expected_len = register_count * 2 + 9; /* Check len ADU */
    rx_len = recv_exact(self->client_socket, rx_adu, expected_len);
    error = (rx_len != expected_len);
    if (!error) {
        int Counter;
        uint16_t rx_transaction_id, rx_protocol_id, rx_message_length;
        uint8_t rx_modbus_address, rx_modbus_function, rx_byte_count;
        rx_transaction_id = get_u16_be(rx_adu, 0);
        rx_protocol_id = get_u16_be(rx_adu, 2);
        rx_message_length = get_u16_be(rx_adu, 4);
        rx_modbus_address = rx_adu[6];
        rx_modbus_function = rx_adu[7];
        rx_byte_count = rx_adu[8];
        error = error || (rx_transaction_id != tx_transaction_id);
        error = error || (rx_protocol_id != tx_protocol_id);
        error = error || (rx_message_length != tx_register_count * 2 + 3);
        error = error || (rx_modbus_address != tx_modbus_address);
        error = error || (rx_modbus_function != tx_modbus_function);
        error = error || (rx_byte_count != tx_register_count * 2);
        if (!error) {
            for (Counter = 0; Counter < tx_register_count; Counter++) {
                uint16_t register_value;
                uint16_t reg_adr;
                register_value = get_u16_be(rx_adu, 9 + Counter * 2);
                reg_adr = (uint16_t)((uint32_t)(Counter + register_address) & 0xFFFF);
                self->MW[reg_adr] = register_value;
            }
        } else {
            fprintf(stderr, "[ERROR] read holding register\n");
        }
    } else {
        fprintf(stderr, "[ERROR] read holding register\n");
    }
}

/********************************************************************************************************************
 * two_uint16_to_float32
 ********************************************************************************************************************/

float two_uint16_to_float32(uint16_t register_value1, uint16_t register_value2)
{
    uint32_t bits;
    float res;
    /* struct.unpack(">f", struct.pack(">HH", value2, value1)) */
    bits = ((uint32_t)register_value2 << 16) | (uint32_t)register_value1;
    memcpy(&res, &bits, sizeof(bits));
    return res;
}

/********************************************************************************************************************
 * Unit test
 ********************************************************************************************************************/

static void __unit_test(void)
{
    int mw0, mw1;
    float mw2mw3;
    ModbusTcpMaster plc1;

    printf("TEST 1\n");
    printf("modbus_tcp_client_write_multiple_holding_register_uint16()\n");
    mw0 = 333;
    modbus_tcp_client_write_multiple_holding_register_uint16("127.0.0.1", MODBUS_TCP_PORT_DEFAULT, 1, 0, mw0);
    printf("send mw0 = %d\n", mw0);
    printf("modbus_tcp_client_read_holding_register_uint16()\n");
    mw0 = modbus_tcp_client_read_holding_register_uint16("127.0.0.1", MODBUS_TCP_PORT_DEFAULT, 1, 0);
    printf("receive mw0 = %d\n", mw0);

    printf("TEST 2\n");
    modbus_tcp_master_init(&plc1);
    start_tcp_client(&plc1, "127.0.0.1", MODBUS_TCP_PORT_DEFAULT);
    mw1 = 777;
    printf("ModbusTcpMaster.write_multiple_holding_register_uint16()\n");
    write_multiple_holding_register_uint16(&plc1, 1, 1, mw1);
    printf("send mw1 = %d\n", mw1);
    printf("ModbusTcpMaster.read_holding_register_uint16()\n");
    mw1 = read_holding_register_uint16(&plc1, 1, 1);
    printf("receive mw1 = %d\n", mw1);

    printf("TEST 3\n");
    mw2mw3 = -555.0f;
    printf("ModbusTcpMaster.write_multiple_holding_register_float32()\n");
    write_multiple_holding_register_float32(&plc1, 1, 2, mw2mw3);
    printf("send mw2mw3 = %f\n", mw2mw3);
    printf("ModbusTcpMaster.read_holding_register_float32()\n");
    mw2mw3 = read_holding_register_float32(&plc1, 1, 2);
    printf("receive mw2mw3 = %f\n", mw2mw3);

    printf("TEST 4\n");
    printf("ModbusTcpMaster.write_single_register()\n");
    {
        int mw4 = 1234;
        int mw5 = 4321;
        printf("send mw4 = %d\n", mw4);
        printf("send mw5 = %d\n", mw5);
        printf("ModbusTcpMaster.write_multiple_holding_register_uint16()\n");
        write_multiple_holding_register_uint16(&plc1, 1, 4, mw4);
        write_multiple_holding_register_uint16(&plc1, 1, 5, mw5);
        read_holding_registers(&plc1, 1, 4, 2);
        printf("receive mw4 = %u\n", (unsigned int)get_mw(&plc1, 4));
        printf("receive mw5 = %u\n", (unsigned int)get_mw(&plc1, 5));
    }

    modbus_tcp_master_close(&plc1);

    printf("press any key for exit...\n");
    (void)getchar();
}

int main(void)
{
    __unit_test();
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