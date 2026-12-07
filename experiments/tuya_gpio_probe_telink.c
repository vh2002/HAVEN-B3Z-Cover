/* Experimental, isolated Telink factory GPIO probe. Do not link or flash yet.
 * The only device operation is a read of one candidate sector, gated by
 * JEDEC capacity and a valid vendor/type. No raw bytes are exported.
 * This is not a guarantee of flash layout or sector retention during OTA.
 */
#ifdef HAL_TELINK
#pragma pack(push, 1)
#include "tl_common.h"
#pragma pack(pop)
#include "telink_size_t_hack.h"
#endif
#include "tuya_gpio_probe.c"

#define HAVEN_FACTORY_ADDR UINT32_C(0x000F8000)
#define HAVEN_FLASH_1M UINT32_C(1048576)
enum haven_probe_status {
    HAVEN_PROBE_OK, HAVEN_PROBE_UNSUPPORTED_FLASH,
    HAVEN_PROBE_NOT_FOUND, HAVEN_PROBE_AMBIGUOUS, HAVEN_PROBE_BAD_INPUT
};
struct haven_probe_report {
    uint32_t flash_size;
    enum haven_probe_status status;
    struct tuya_gpio_result gpio;
};
typedef uint32_t (*haven_read_mid_fn)(void);
typedef void (*haven_read_fn)(uint32_t addr, uint32_t len, uint8_t *dst);

static uint32_t capacity_from_mid(uint32_t mid) {
    unsigned vendor = mid & 0xffu;
    unsigned type = (mid >> 8) & 0xffu;
    unsigned capacity = (mid >> 16) & 0xffu;
    if (vendor == 0 || vendor == 255 || type == 0 || type == 255 ||
        capacity < 0x10 || capacity > 0x17) return 0;
    return UINT32_C(1) << capacity;
}

enum haven_probe_status haven_gpio_probe(haven_read_mid_fn read_mid,
                                         haven_read_fn read_data,
                                         struct haven_probe_report *report) {
    if (!report) return HAVEN_PROBE_BAD_INPUT;
    memset(report, 0, sizeof(*report));
    for (int i = 0; i < TUYA_FIELD_COUNT; i++) report->gpio.value[i] = -1;
    report->status = HAVEN_PROBE_BAD_INPUT;
    if (!read_mid || !read_data) return report->status;
    report->flash_size = capacity_from_mid(read_mid());
    report->status = HAVEN_PROBE_UNSUPPORTED_FLASH;
    if (report->flash_size != HAVEN_FLASH_1M) return report->status;
    static uint8_t scratch[TUYA_SECTOR_SIZE];
    for (uint32_t offset = 0; offset < TUYA_SECTOR_SIZE; offset += 256)
        read_data(HAVEN_FACTORY_ADDR + offset, 256, scratch + offset);
    enum tuya_status st = tuya_parse_factory_record(scratch, sizeof(scratch), &report->gpio);
    memset(scratch, 0, sizeof(scratch));
    switch (st) {
        case TUYA_OK: report->status = HAVEN_PROBE_OK; break;
        case TUYA_NOT_FOUND: report->status = HAVEN_PROBE_NOT_FOUND; break;
        case TUYA_AMBIGUOUS: report->status = HAVEN_PROBE_AMBIGUOUS; break;
        default: report->status = HAVEN_PROBE_BAD_INPUT; break;
    }
    if (report->status != HAVEN_PROBE_OK)
        for (int i = 0; i < TUYA_FIELD_COUNT; i++) report->gpio.value[i] = -1;
    return report->status;
}

#ifdef HAL_TELINK
static uint32_t telink_mid(void) { return flash_read_raw_mid(); }
static void telink_read(uint32_t addr, uint32_t len, uint8_t *dst) {
    flash_read_page(addr, len, dst);
}
enum haven_probe_status haven_telink_gpio_probe(struct haven_probe_report *report) {
    return haven_gpio_probe(telink_mid, telink_read, report);
}
#endif

#ifdef HAVEN_PROBE_SELFTEST
#include <assert.h>
#include <stdio.h>
static uint32_t mock_mid_value;
static uint32_t read_count;
static uint8_t fake_sector[TUYA_SECTOR_SIZE];
static uint32_t mock_mid(void) { return mock_mid_value; }
static void mock_read(uint32_t addr, uint32_t len, uint8_t *dst) {
    assert(addr == HAVEN_FACTORY_ADDR + read_count * 256 && len == 256);
    assert(read_count < 16);
    memcpy(dst, fake_sector + read_count++ * 256, len);
}
int main(void) {
    struct haven_probe_report r;
    mock_mid_value = UINT32_C(0x1360c8);
    assert(haven_gpio_probe(mock_mid, mock_read, &r) == HAVEN_PROBE_UNSUPPORTED_FLASH);
    assert(r.flash_size == 524288 && read_count == 0);
    mock_mid_value = 0xffffff;
    assert(haven_gpio_probe(mock_mid, mock_read, &r) == HAVEN_PROBE_UNSUPPORTED_FLASH);
    assert(r.flash_size == 0 && read_count == 0);
    mock_mid_value = UINT32_C(0x1460c8);
    memset(fake_sector, 0xff, sizeof(fake_sector));
    const char *f = "{ch_num:2,rl1_pin:12,rl2_pin:11,i_bt1:5,i_bt2:4,}";
    tuya_make_fixture(fake_sector, f);
    assert(haven_gpio_probe(mock_mid, mock_read, &r) == HAVEN_PROBE_OK);
    assert(r.flash_size == 1048576 && read_count == 16);
    assert(r.gpio.value[RL1_PIN] == 12 && r.gpio.value[RL2_PIN] == 11);
    read_count = 0;
    memset(fake_sector, 0xff, sizeof(fake_sector));
    assert(haven_gpio_probe(mock_mid, mock_read, &r) == HAVEN_PROBE_NOT_FOUND);
    assert(r.gpio.value[RL1_PIN] == -1 && read_count == 16);
    read_count = 0;
    tuya_make_fixture(fake_sector, f);
    fake_sector[20] ^= 1;
    assert(haven_gpio_probe(mock_mid, mock_read, &r) == HAVEN_PROBE_BAD_INPUT);
    assert(r.gpio.value[RL1_PIN] == -1 && read_count == 16);
    puts("HAVEN guarded probe self-tests passed");
    return 0;
}
#endif
