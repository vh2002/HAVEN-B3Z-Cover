#include "haven_real_travel.h"

#define HR_NUMERIC_MAX_MS 180000u

bool hr_valid(const hr_settings *s) {
    return s->up_ms >= 100u && s->down_ms >= 100u &&
           s->up_ms <= s->hard_limit_ms && s->down_ms <= s->hard_limit_ms &&
           s->hard_limit_ms <= HR_NUMERIC_MAX_MS;
}
static uint16_t crc16(const uint8_t *b, unsigned n) {
    uint16_t crc = 0xffffu;
    while (n--) {
        crc ^= (uint16_t)*b++ << 8;
        for (unsigned i = 0; i < 8; ++i)
            crc = (uint16_t)((crc << 1) ^ ((crc & 0x8000u) ? 0x1021u : 0u));
    }
    return crc;
}
static void put32(uint8_t *b, uint32_t v) {
    for (unsigned i = 0; i < 4; ++i) b[i] = (uint8_t)(v >> (8u*i));
}
static uint32_t get32(const uint8_t *b) {
    uint32_t v = 0;
    for (unsigned i = 0; i < 4; ++i) v |= (uint32_t)b[i] << (8u*i);
    return v;
}
bool hr_encode(const hr_settings *s, uint8_t b[HR_RECORD_SIZE]) {
    if (!hr_valid(s)) return false;
    b[0] = 0x48; b[1] = 0x52; b[2] = 1;
    b[3] = (s->switch_reverse ? 1u : 0u) | (s->motor_reverse ? 2u : 0u);
    put32(b+4, s->up_ms);
    put32(b+8, s->down_ms);
    put32(b+12, s->hard_limit_ms);
    uint16_t crc = crc16(b, 16);
    b[16] = (uint8_t)crc; b[17] = (uint8_t)(crc >> 8);
    return true;
}
bool hr_decode(const uint8_t b[HR_RECORD_SIZE], hr_settings *s) {
    if (b[0] != 0x48 || b[1] != 0x52 || b[2] != 1 || (b[3] & 0xfcu) ||
        crc16(b, 16) != (uint16_t)(b[16] | ((uint16_t)b[17] << 8)))
        return false;
    hr_settings v = {.up_ms = get32(b+4), .down_ms = get32(b+8),
        .hard_limit_ms = get32(b+12), .switch_reverse = (b[3]&1u)!=0,
        .motor_reverse = (b[3]&2u)!=0};
    if (!hr_valid(&v)) return false;
    *s = v;
    return true;
}
bool hr_begin(hr_deadline *d, const hr_settings *s, uint32_t now, uint32_t planned_ms) {
    /* Never reset an active deadline on repeated requests. */
    if (d->active || !hr_valid(s) || planned_ms == 0 || planned_ms > s->hard_limit_ms)
        return false;
    *d = (hr_deadline){.started = now, .planned_ms = planned_ms,
        .hard_limit_ms = s->hard_limit_ms, .active = true};
    return true;
}
hr_status hr_check(const hr_deadline *d, uint32_t now) {
    if (!d->active) return HR_IDLE;
    uint32_t elapsed = now - d->started;
    /* A delayed poll beyond the hard deadline is a fault, not success. */
    if (elapsed >= d->hard_limit_ms) return HR_LIMIT_DUE;
    if (elapsed >= d->planned_ms) return HR_TARGET_DUE;
    return HR_RUNNING;
}
void hr_cancel(hr_deadline *d) {
    *d = (hr_deadline){0};
}
