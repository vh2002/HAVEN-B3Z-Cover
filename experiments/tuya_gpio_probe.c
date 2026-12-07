/* Experimental, host-testable Tuya GPIO parser. NOT part of firmware build.
 * Input: one already-read 4 KiB candidate configuration sector.
 * Output: fixed allowlist of numeric GPIO metadata only. No raw flash export.
 * No flash accesses, GPIO writes, pin mapping, or credential handling.
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum { TUYA_SECTOR_SIZE = 4096 };
enum tuya_field {
    CH_NUM, RL1_PIN, RL2_PIN, RL1_LV, RL2_LV,
    BT1_PIN, BT2_PIN, I_BT1, I_BT2, BT1_LV, BT2_LV,
    TOTAL_BT_PIN, NETLED1_PIN, NETLED1_LV, BT_TYPE,
    RL_ON1_PIN, RL_OFF1_PIN, RL_ON2_PIN, RL_OFF2_PIN,
    TUYA_FIELD_COUNT
};
static const char *const field_names[TUYA_FIELD_COUNT] = {
    "ch_num", "rl1_pin", "rl2_pin", "rl1_lv", "rl2_lv",
    "bt1_pin", "bt2_pin", "i_bt1", "i_bt2", "bt1_lv", "bt2_lv",
    "total_bt_pin", "netled1_pin", "netled1_lv", "bt_type",
    "rl_on1_pin", "rl_off1_pin", "rl_on2_pin", "rl_off2_pin"
};
struct tuya_gpio_result {
    int16_t value[TUYA_FIELD_COUNT]; /* -1 = absent */
    size_t offset;
};
enum tuya_status { TUYA_OK, TUYA_NOT_FOUND, TUYA_AMBIGUOUS, TUYA_BAD_INPUT };

static int field_index(const uint8_t *p, size_t n) {
    for (int i = 0; i < TUYA_FIELD_COUNT; i++)
        if (strlen(field_names[i]) == n && !memcmp(p, field_names[i], n))
            return i;
    return -1;
}
static int is_space(uint8_t c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
static int parse_number(const uint8_t *p, size_t n) {
    unsigned v = 0;
    while (n && is_space(*p)) { p++; n--; }
    while (n && is_space(p[n-1])) n--;
    if (!n || n > 3) return -1;
    for (size_t i = 0; i < n; i++) {
        if (p[i] < '0' || p[i] > '9') return -1;
        v = v * 10u + (unsigned)(p[i] - '0');
    }
    return v <= 255 ? (int)v : -1;
}
static int parse_object(const uint8_t *p, size_t n, struct tuya_gpio_result *out) {
    for (int i = 0; i < TUYA_FIELD_COUNT; i++) out->value[i] = -1;
    uint32_t seen = 0;
    size_t pos = 0;
    while (pos < n) {
        size_t end = pos;
        while (end < n && p[end] != ',') end++;
        size_t colon = pos;
        while (colon < end && p[colon] != ':') colon++;
        if (colon < end) {
            size_t k = pos, k_end = colon;
            while (k < k_end && is_space(p[k])) k++;
            while (k_end > k && is_space(p[k_end-1])) k_end--;
            int idx = field_index(p+k, k_end-k);
            if (idx >= 0) {
                uint32_t bit = UINT32_C(1) << idx;
                if (seen & bit) return 0;
                seen |= bit;
                int v = parse_number(p+colon+1, end-colon-1);
                if (v < 0) return 0;
                out->value[idx] = (int16_t)v;
            }
        }
        pos = end < n ? end+1 : n;
    }
    /* Accept only a recognizable two-channel candidate. Never apply pins. */
    return out->value[CH_NUM] == 2 &&
           out->value[RL1_PIN] >= 0 && out->value[RL1_PIN] <= 16 &&
           out->value[RL2_PIN] >= 0 && out->value[RL2_PIN] <= 16 &&
           out->value[RL1_PIN] != out->value[RL2_PIN];
}
enum tuya_status tuya_parse_gpio_sector(const uint8_t *sector, size_t n,
                                         struct tuya_gpio_result *out) {
    if (!sector || !out || n != TUYA_SECTOR_SIZE) return TUYA_BAD_INPUT;
    memset(out, 0, sizeof(*out));
    unsigned matches = 0;
    for (size_t i = 0; i < n; i++) {
        if (sector[i] != '{') continue;
        size_t end = i+1;
        while (end < n && sector[end] != '}' && sector[end] != '{' &&
               sector[end] >= 32 && sector[end] <= 126) end++;
        if (end == n || sector[end] != '}') continue;
        struct tuya_gpio_result candidate;
        if (parse_object(sector+i+1, end-i-1, &candidate)) {
            candidate.offset = i;
            if (++matches > 1) {
                memset(out, 0, sizeof(*out));
                return TUYA_AMBIGUOUS;
            }
            *out = candidate;
        }
        i = end;
    }
    return matches ? TUYA_OK : TUYA_NOT_FOUND;
}

/* Verified stock factory record format: LE magic, CRC32, uint16 length,
 * followed by the unquoted Tuya configuration object.
 * CRC is integrity checking only, not hardware identity authentication.
 */
static uint32_t tuya_read_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint32_t tuya_crc32(const uint8_t *p, size_t n) {
    uint32_t crc = UINT32_C(0xffffffff);
    for (size_t i = 0; i < n; i++) {
        crc ^= p[i];
        for (unsigned bit = 0; bit < 8; bit++)
            crc = (crc >> 1) ^ ((crc & 1) ? UINT32_C(0xedb88320) : 0);
    }
    return crc ^ UINT32_C(0xffffffff);
}

enum tuya_status tuya_parse_factory_record(const uint8_t *sector, size_t n,
                                            struct tuya_gpio_result *out) {
    if (!sector || !out || n != TUYA_SECTOR_SIZE) return TUYA_BAD_INPUT;
    memset(out, 0, sizeof(*out));
    for (int i = 0; i < TUYA_FIELD_COUNT; i++) out->value[i] = -1;
    if (tuya_read_le32(sector) != UINT32_C(0xdeadbeef)) return TUYA_NOT_FOUND;
    size_t len = (size_t)sector[8] | ((size_t)sector[9] << 8);
    if (len < 2 || len > n - 10) return TUYA_BAD_INPUT;
    const uint8_t *record = sector + 10;
    if (record[0] != '{' || record[len-1] != '}' ||
        tuya_crc32(record, len) != tuya_read_le32(sector+4))
        return TUYA_BAD_INPUT;
    for (size_t i = 1; i < len-1; i++) {
        if (record[i] < 32 || record[i] > 126 ||
            record[i] == '{' || record[i] == '}')
            return TUYA_BAD_INPUT;
    }
    struct tuya_gpio_result candidate;
    if (!parse_object(record+1, len-2, &candidate)) return TUYA_NOT_FOUND;
    candidate.offset = 10;
    *out = candidate;
    return TUYA_OK;
}

#if defined(TUYA_GPIO_SELFTEST) || defined(HAVEN_PROBE_SELFTEST)
static void tuya_make_fixture(uint8_t *sector, const char *record) {
    size_t len = strlen(record);
    uint32_t crc = tuya_crc32((const uint8_t *)record, len);
    memset(sector, 0xff, TUYA_SECTOR_SIZE);
    sector[0] = 0xef; sector[1] = 0xbe; sector[2] = 0xad; sector[3] = 0xde;
    for (unsigned i = 0; i < 4; i++) sector[4+i] = (uint8_t)(crc >> (8*i));
    sector[8] = (uint8_t)len;
    sector[9] = (uint8_t)(len >> 8);
    memcpy(sector+10, record, len);
}
#endif

#ifdef TUYA_GPIO_SELFTEST
#include <assert.h>
#include <stdio.h>
int main(void) {
    uint8_t sector[TUYA_SECTOR_SIZE];
    struct tuya_gpio_result result;
    const char *fixture = "{rl1_lv:1,bt_type:0,netled1_lv:1,total_bt_pin:13,netled1_pin:10,rl2_lv:1,rl2_pin:11,ch_num:2,rl1_pin:12,i_bt1:5,i_bt2:4,crc:112,}";
    memset(sector, 0xff, sizeof(sector));
    memcpy(sector+10, fixture, strlen(fixture));
    assert(tuya_parse_gpio_sector(sector, sizeof(sector), &result) == TUYA_OK);
    assert(result.offset == 10 && result.value[RL1_PIN] == 12 && result.value[RL2_PIN] == 11);
    assert(result.value[I_BT1] == 5 && result.value[BT1_PIN] == -1);
    memcpy(sector+1024, fixture, strlen(fixture));
    assert(tuya_parse_gpio_sector(sector, sizeof(sector), &result) == TUYA_AMBIGUOUS);
    memset(sector, 0xff, sizeof(sector));
    assert(tuya_parse_gpio_sector(sector, sizeof(sector), &result) == TUYA_NOT_FOUND);
    assert(tuya_parse_gpio_sector(sector, 10, &result) == TUYA_BAD_INPUT);
    const char *bad = "{ch_num:2,rl1_pin:12,rl1_pin:11,rl2_pin:10}";
    memcpy(sector, bad, strlen(bad));
    assert(tuya_parse_gpio_sector(sector, sizeof(sector), &result) == TUYA_NOT_FOUND);
    assert(tuya_crc32((const uint8_t *)"123456789", 9) == UINT32_C(0xcbf43926));
    tuya_make_fixture(sector, fixture);
    assert(tuya_parse_factory_record(sector, sizeof(sector), &result) == TUYA_OK);
    assert(result.value[RL1_PIN] == 12 && result.offset == 10);
    sector[20] ^= 1;
    assert(tuya_parse_factory_record(sector, sizeof(sector), &result) == TUYA_BAD_INPUT);
    tuya_make_fixture(sector, fixture);
    sector[9] = 0xff;
    assert(tuya_parse_factory_record(sector, sizeof(sector), &result) == TUYA_BAD_INPUT);
    tuya_make_fixture(sector, bad);
    assert(tuya_parse_factory_record(sector, sizeof(sector), &result) == TUYA_NOT_FOUND);
    puts("Tuya GPIO parser self-tests passed");
    return 0;
}
#endif
