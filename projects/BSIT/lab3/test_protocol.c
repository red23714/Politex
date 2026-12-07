/* Юнит-тесты логики туннеля (без сети): упаковка/разбор заголовка,
 * сборка сообщений из чанков, порядок доставки, порча и повторы. */
#include "common.h"

static int failures = 0;
#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        failures++; \
    } \
} while (0)

static void test_hdr_roundtrip(void)
{
    uint8_t buf[TUN_HDR_LEN];
    tun_hdr h;
    tun_pack(buf, TUN_TYPE_DATA, TUN_FLAG_FROM_VICTIM, 0x1234, 0xDEADBEEF,
             TUN_HDR_LEN + 100);
    CHECK(tun_parse(buf, TUN_HDR_LEN, &h) == 0);
    CHECK(h.type == TUN_TYPE_DATA);
    CHECK(h.flags == TUN_FLAG_FROM_VICTIM);
    CHECK(h.session == 0x1234);
    CHECK(h.seq == 0xDEADBEEF);
    CHECK(h.total == TUN_HDR_LEN + 100);
    CHECK(memcmp(buf, "TUN2", 4) == 0);
}

static void test_hdr_reject(void)
{
    uint8_t buf[TUN_HDR_LEN];
    tun_hdr h;
    tun_pack(buf, TUN_TYPE_DATA, 0, 1, 0, TUN_HDR_LEN);
    buf[0] = 'X';                          /* сломана сигнатура */
    CHECK(tun_parse(buf, TUN_HDR_LEN, &h) == -1);
    tun_pack(buf, TUN_TYPE_DATA, 0, 1, 0, TUN_HDR_LEN);
    buf[4] = 99;                           /* неверный тип */
    CHECK(tun_parse(buf, TUN_HDR_LEN, &h) == -1);
    CHECK(tun_parse(buf, 8, &h) == -1);    /* слишком короткий */
}

static void test_reasm_single(void)
{
    tun_reasm r;
    tun_hdr h;
    uint8_t data[8] = "payload";
    uint8_t buf[TUN_HDR_LEN + 8];
    tun_reasm_reset(&r);
    tun_pack(buf, TUN_TYPE_DATA, 0, 1, 0, TUN_HDR_LEN + 8);
    memcpy(buf + TUN_HDR_LEN, data, 8);
    CHECK(tun_parse(buf, sizeof buf, &h) == 0);
    CHECK(tun_reasm_put(&r, &h, buf + TUN_HDR_LEN, 8) == 1);
    CHECK(r.total == TUN_HDR_LEN + 8);
    CHECK(memcmp(r.buf, data, 8) == 0);
}

static void test_reasm_multi_out_of_order(void)
{
    tun_reasm r;
    tun_hdr h;
    uint8_t payload[200];
    uint8_t chunk[TUN_HDR_LEN + TUN_CHUNK];
    uint32_t i, order[] = { 2, 0, 1 };
    int rc = 0;

    for (i = 0; i < sizeof payload; i++)
        payload[i] = (uint8_t)(i * 7 + 3);
    tun_reasm_reset(&r);
    {
        uint32_t total = TUN_HDR_LEN + (uint32_t)sizeof payload;
        for (i = 0; i < 3; i++) {
            uint32_t idx = order[i];
            int off = (int)(idx * TUN_CHUNK);
            int clen = (int)sizeof payload - off;
            if (clen > TUN_CHUNK) clen = TUN_CHUNK;
            tun_pack(chunk, TUN_TYPE_DATA, 0, 1, idx, total);
            memcpy(chunk + TUN_HDR_LEN, payload + off, (size_t)clen);
            CHECK(tun_parse(chunk, TUN_HDR_LEN + clen, &h) == 0);
            rc = tun_reasm_put(&r, &h, chunk + TUN_HDR_LEN, clen);
        }
    }
    CHECK(rc == 1);
    CHECK(memcmp(r.buf, payload, sizeof payload) == 0);
}

static void test_reasm_duplicate(void)
{
    tun_reasm r;
    tun_hdr h;
    uint8_t data[8] = "payload";
    uint8_t buf[TUN_HDR_LEN + 8];
    tun_reasm_reset(&r);
    tun_pack(buf, TUN_TYPE_DATA, 0, 1, 0, TUN_HDR_LEN + 8);
    memcpy(buf + TUN_HDR_LEN, data, 8);
    CHECK(tun_parse(buf, sizeof buf, &h) == 0);
    CHECK(tun_reasm_put(&r, &h, buf + TUN_HDR_LEN, 8) == 1);
    /* дубликат того же чанка (ретранмит после сборки) */
    CHECK(tun_reasm_put(&r, &h, buf + TUN_HDR_LEN, 8) == 1);
}

int main(void)
{
    test_hdr_roundtrip();
    test_hdr_reject();
    test_reasm_single();
    test_reasm_multi_out_of_order();
    test_reasm_duplicate();
    if (failures == 0)
        printf("Все тесты пройдены.\n");
    return failures ? 1 : 0;
}
