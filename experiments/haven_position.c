#include "haven_position.h"

bool hp_init(hp_position *p, uint32_t up_ms, uint32_t down_ms) {
    *p = (hp_position){0};
    /* Bound multiplication by 10000 to uint32_t, and limit candidate travel. */
    if (up_ms < 100u || up_ms > 180000u || down_ms < 100u || down_ms > 180000u)
        return false;
    p->up_ms = up_ms;
    p->down_ms = down_ms;
    p->configured = true;
    return true;
}
bool hp_reference(hp_position *p, uint8_t percent) {
    if (!p->configured || p->moving != HW_IDLE || (percent != 0 && percent != 100))
        return false;
    p->bp = (uint16_t)percent * 100u;
    p->known = true;
    return true;
}
void hp_begin(hp_position *p, hw_cmd direction, uint32_t now) {
    if (!p->configured || p->moving != HW_IDLE || (direction != HW_UP && direction != HW_DOWN))
        return;
    p->moving = direction;
    p->started = now;
    p->start_bp = p->bp;
    p->started_known = p->known;
}
void hp_update(hp_position *p, uint32_t now) {
    if (p->moving == HW_IDLE || !p->started_known) return;
    uint32_t duration = p->moving == HW_UP ? p->up_ms : p->down_ms;
    uint32_t elapsed = now - p->started;
    uint32_t delta = elapsed >= duration ? HP_MAX_BP : elapsed * HP_MAX_BP / duration;
    if (p->moving == HW_UP) {
        uint32_t sum = p->start_bp + delta;
        p->bp = sum >= HP_MAX_BP ? HP_MAX_BP : (uint16_t)sum;
    } else {
        p->bp = delta >= p->start_bp ? 0u : (uint16_t)(p->start_bp - delta);
    }
}
void hp_end(hp_position *p, uint32_t now) {
    /* Unknown position stays unknown even after a timed full stroke.
       Only the caller's explicit reference can establish an endpoint. */
    hp_update(p, now);
    p->moving = HW_IDLE;
}
uint8_t hp_percent(const hp_position *p) {
    return p->known ? (uint8_t)((p->bp + 50u) / 100u) : HP_UNKNOWN;
}
bool hp_plan(const hp_position *p, uint8_t target, hw_cmd *direction, uint32_t *duration_ms) {
    if (!p->configured || !p->known || p->moving != HW_IDLE || target > 100u)
        return false;
    uint16_t bp = (uint16_t)target * 100u;
    uint32_t delta, travel;
    if (bp == p->bp) {
        *direction = HW_IDLE;
        *duration_ms = 0;
        return true;
    }
    if (bp > p->bp) {
        *direction = HW_UP;
        delta = bp - p->bp;
        travel = p->up_ms;
    } else {
        *direction = HW_DOWN;
        delta = p->bp - bp;
        travel = p->down_ms;
    }
    /* Round up, without truncating to a too-short commanded pulse. */
    *duration_ms = (delta * travel + HP_MAX_BP - 1u) / HP_MAX_BP;
    return true;
}
bool hp_reached(const hp_position *p, uint8_t target) {
    if (!p->known || target > 100u) return false;
    uint16_t bp = (uint16_t)target * 100u;
    if (p->moving == HW_UP) return p->bp >= bp;
    if (p->moving == HW_DOWN) return p->bp <= bp;
    return p->bp == bp;
}
