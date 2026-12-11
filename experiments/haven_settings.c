/* v138 isolated settings record; no raw flash access.
 * Only the application NVM item assigned in nvm_items.h is touched. */
#include "hal/nvm.h"
#include "device_config/nvm_items.h"

typedef struct {
    uint16_t up_ms, down_ms;
    bool switch_reverse, motor_reverse;
} haven_settings;

#define SETTINGS_DEFAULTS 0u
#define SETTINGS_STORED 1u
#define SETTINGS_FAULT 2u
#define SETTINGS_SIZE 10u

static uint16_t settings_crc(const uint8_t *b, unsigned n) {
    uint16_t crc = 0xffffu;
    while (n--) {
        crc ^= (uint16_t)*b++ << 8;
        for (unsigned i = 0; i < 8; ++i)
            crc = (uint16_t)((crc << 1) ^ ((crc & 0x8000u) ? 0x1021u : 0u));
    }
    return crc;
}
static bool settings_valid(const haven_settings *s) {
    return s->up_ms >= 100u && s->up_ms <= RUN_MS &&
           s->down_ms >= 100u && s->down_ms <= RUN_MS;
}
static void settings_encode(const haven_settings *s, uint8_t b[SETTINGS_SIZE]) {
    b[0] = 0x48; b[1] = 0x42; b[2] = 1;
    b[3] = (s->switch_reverse ? 1u : 0u) | (s->motor_reverse ? 2u : 0u);
    b[4] = (uint8_t)s->up_ms; b[5] = (uint8_t)(s->up_ms >> 8);
    b[6] = (uint8_t)s->down_ms; b[7] = (uint8_t)(s->down_ms >> 8);
    uint16_t crc = settings_crc(b, 8);
    b[8] = (uint8_t)crc; b[9] = (uint8_t)(crc >> 8);
}
static bool settings_decode(const uint8_t b[SETTINGS_SIZE], haven_settings *s) {
    if (b[0] != 0x48 || b[1] != 0x42 || b[2] != 1 || (b[3] & 0xfcu) ||
        settings_crc(b, 8) != (uint16_t)(b[8] | ((uint16_t)b[9] << 8)))
        return false;
    haven_settings v = {
        .up_ms = (uint16_t)(b[4] | ((uint16_t)b[5] << 8)),
        .down_ms = (uint16_t)(b[6] | ((uint16_t)b[7] << 8)),
        .switch_reverse = (b[3] & 1u) != 0,
        .motor_reverse = (b[3] & 2u) != 0,
    };
    if (!settings_valid(&v)) return false;
    *s = v;
    return true;
}
static uint8_t settings_load(haven_settings *s) {
    uint8_t b[SETTINGS_SIZE];
    hal_nvm_status_t status = hal_nvm_read(NV_ITEM_HAVEN_B3Z_SETTINGS, SETTINGS_SIZE, b);
    if (status == HAL_NVM_NOT_FOUND) return SETTINGS_DEFAULTS;
    if (status != HAL_NVM_SUCCESS || !settings_decode(b, s)) return SETTINGS_FAULT;
    return SETTINGS_STORED;
}
static bool settings_save(const haven_settings *s) {
    uint8_t b[SETTINGS_SIZE], readback[SETTINGS_SIZE];
    if (!settings_valid(s)) return false;
    settings_encode(s, b);
    if (hal_nvm_write(NV_ITEM_HAVEN_B3Z_SETTINGS, SETTINGS_SIZE, b) != HAL_NVM_SUCCESS ||
        hal_nvm_read(NV_ITEM_HAVEN_B3Z_SETTINGS, SETTINGS_SIZE, readback) != HAL_NVM_SUCCESS)
        return false;
    for (unsigned i = 0; i < SETTINGS_SIZE; ++i)
        if (b[i] != readback[i]) return false;
    return true;
}
