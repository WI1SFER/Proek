#include "core.h"

/* xorshift32 — детерминированный на всех платформах, без libc rand(). */
static uint32_t g_rng_state = 1u;

void rng_seed(uint32_t s)
{
    g_rng_state = s ? s : 1u;
}

uint32_t rng_next(void)
{
    uint32_t x = g_rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rng_state = x;
    return x;
}

/* CRC32 (IEEE 802.3), считается по байтам — порядок байт не влияет. */
uint32_t crc32_buf(const uint8_t *data, size_t len)
{
    uint32_t crc = 0xFFFFFFFFu;
    size_t i;
    int k;

    for (i = 0; i < len; i++) {
        crc ^= (uint32_t)data[i];
        for (k = 0; k < 8; k++) {
            if (crc & 1u)
                crc = (crc >> 1) ^ 0xEDB88320u;
            else
                crc >>= 1;
        }
    }
    return crc ^ 0xFFFFFFFFu;
}
