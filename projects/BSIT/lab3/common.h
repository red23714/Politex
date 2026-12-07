/* BSIT. Лабораторная работа 3. Вариант 2 - ICMP-туннель.
 * Общий код: инкапсуляция сообщений в поле данных ICMP Echo.
 *
 * Схема туннеля:
 *   victim -> C2 : ICMP Echo Request  (type 8),  flags bit0 = 1
 *   C2 -> victim : ICMP Echo Reply    (type 0),  flags bit0 = 0
 *
 * Заголовок туннеля (первые 16 байт поля данных ICMP):
 *   magic[4]  = "TUN2"  - сигнатура (константа реализации)
 *   type      - тип сообщения туннеля: HELLO/DATA/ACK/BYE
 *   flags     - bit0: направление (1 = от жертвы, 0 = от C2)
 *   session   - id сеанса (big endian)
 *   seq       - номер чанка (big endian)
 *   total     - полная длина сообщения (big endian, только для DATA)
 *
 * Надёжность: stop-and-wait - отправитель ждёт ACK(seq), таймаут 1 c,
 * до 5 повторов. Приёмник собирает чанки по seq до total.
 */
#ifndef BSIT_LAB3_COMMON_H
#define BSIT_LAB3_COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>

#ifdef _WIN32
#  define WIN32_LEAN_AND_MEAN
#  include <winsock2.h>
#  include <ws2tcpip.h>
#  include <windows.h>
#  define SOCK_T        SOCKET
#  define SOCK_INVALID  INVALID_SOCKET
#  define sock_close(s) closesocket(s)
#  define LAST_ERR      WSAGetLastError()
#else
#  include <unistd.h>
#  include <errno.h>
#  include <fcntl.h>
#  include <sys/socket.h>
#  include <sys/select.h>
#  include <arpa/inet.h>
#  include <net/if.h>
#  include <ifaddrs.h>
#  define SOCKET        int
#  define SOCK_T        int
#  define SOCK_INVALID  (-1)
#  define sock_close(s) close(s)
#  define LAST_ERR      errno
#endif

/* ---- параметры протокола ---- */
#define TUN_MAGIC       "TUN2"
#define TUN_MAGIC_LEN   4
#define TUN_HDR_LEN     16
#define TUN_CHUNK       96          /* байт данных в одном ICMP-пакете */
#define TUN_MSG_MAX     32768       /* предел длины одного сообщения */
#define TUN_MAX_CHUNKS  (TUN_MSG_MAX / TUN_CHUNK + 1)
#define TUN_ACK_TIMEOUT_MS   1000
#define TUN_ACK_RETRIES      5
#define TUN_HELLO_PERIOD_MS  1500

#define TUN_TYPE_HELLO  1
#define TUN_TYPE_DATA   2
#define TUN_TYPE_ACK    3
#define TUN_TYPE_BYE    4

#define TUN_FLAG_FROM_VICTIM 0x01

typedef struct {
    char     magic[4];
    uint8_t  type;
    uint8_t  flags;
    uint16_t session;   /* BE */
    uint32_t seq;       /* BE */
    uint32_t total;     /* BE */
} tun_hdr;

/* ---- сетевые helpers (common.c) ---- */
int  sock_init(void);
void sock_done(void);
SOCK_T raw_icmp_socket(void);            /* SOCK_RAW, IPPROTO_ICMP */
int  icmp_cksum_ok_dummy(void);          /* (заглушка для симметрии API) */
uint16_t ip_checksum(const void *data, size_t len);

/* собрать и отправить ICMP echo (type 8 - request, 0 - reply) */
int icmp_send_echo(SOCK_T s, uint32_t dst_ip_net, uint8_t icmp_type,
                   uint16_t id, uint16_t seq,
                   const void *payload, int payload_len);

/* принять ICMP echo (expect_src = 0 - любой источник), тип expect_type.
 * возвращает 0 и заполняет поля (src_out - адрес отправителя),
 * -1 - таймаут. */
int icmp_recv_echo(SOCK_T s, uint32_t expect_src, uint8_t expect_type,
                   long timeout_ms, uint32_t *src_out,
                   uint16_t *id, uint16_t *seq,
                   const uint8_t **payload, int *payload_len);

uint32_t ip_from_string(const char *s);
void     ip_to_string(uint32_t ip_net, char *out, size_t outsz);
uint32_t ip_my_source(uint32_t dst_ip_net); /* маршрутизация: src для dst */

/* ---- заголовок туннеля ---- */
void tun_pack(uint8_t *buf, uint8_t type, uint8_t flags,
              uint16_t session, uint32_t seq, uint32_t total);
int  tun_parse(const uint8_t *payload, int payload_len, tun_hdr *h);
     /* 0 - ок, -1 - не наш пакет (нет сигнатуры/короткий) */

/* ---- сборка сообщений из чанков ---- */
typedef struct {
    uint8_t  buf[TUN_MSG_MAX];
    uint32_t total;
    uint32_t got;
    uint32_t nchunks;
    long     started;   /* mono_ms начала сборки (для сброса устаревшей) */
    uint8_t  have[TUN_MAX_CHUNKS];
} tun_reasm;

void tun_reasm_reset(tun_reasm *r);
int  tun_reasm_put(tun_reasm *r, const tun_hdr *h,
                   const uint8_t *data, int dlen);
     /* 0 - ждём ещё, 1 - сообщение собрано, -1 - ошибка */

/* ---- надёжная передача поверх ICMP (common.c) ---- */
typedef struct {
    SOCK_T   fd;
    uint32_t peer;        /* IP узла напротив (network order) */
    uint16_t session;     /* id сеанса */
    uint8_t  my_type;     /* 8 - клиент (requests), 0 - C2 (replies) */
    uint8_t  peer_type;   /* тип пакетов напротив */
    uint8_t  tx_dir;      /* бит направления в исходящих */
    uint8_t  rx_dir;      /* бит направления во входящих */
    tun_reasm rx;
    /* сообщение, принятое целиком во время ожидания ACK при отправке
     * (чтобы не потерять его из-за перекрытия передач) */
    uint8_t  pending[TUN_MSG_MAX];
    int      pending_len;
    int      peer_closed;  /* получен BYE от узла */
    uint16_t icmp_id;
    uint16_t icmp_seq;
} tun_ep;

void ep_init(tun_ep *ep, SOCK_T fd, uint32_t peer, uint16_t session,
             int is_client);
int  ep_send_msg(tun_ep *ep, const void *msg, int len);
     /* 0 - доставлено, -1 - узел не отвечает */
int  ep_recv_msg(tun_ep *ep, void *out, int outmax, long timeout_ms);
     /* >0 длина сообщения, 0 - таймаут, -2 - received BYE */

/* ---- утилиты ---- */
void now_string(char *buf, size_t sz);
long mono_ms(void);

#endif
