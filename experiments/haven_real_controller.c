#include "haven_real_controller.h"

void hrc_init(hr_controller *r, uint32_t now) {
    *r = (hr_controller){0};
    hw_init(&r->arbiter, now);
}
static bool idle_released(const hr_controller *r, uint8_t raw) {
    return raw == 3 && !r->arbiter.conflict &&
           r->arbiter.moving == HW_IDLE && r->arbiter.pending == HW_IDLE &&
           !r->deadline.active && !r->target_active;
}
bool hrc_commission(hr_controller *r, const hr_settings *s, uint32_t now, uint8_t raw) {
    if (!idle_released(r, raw) || !hr_valid(s) ||
        s->up_ms >= s->hard_limit_ms || s->down_ms >= s->hard_limit_ms)
        return false;
    r->settings = *s;
#ifdef HAVEN_B3Z_AUTO_REFERENCE
    r->reference_queued = r->reference_followup = false;
#endif
    r->commissioned = hp_init(&r->position, s->up_ms, s->down_ms);
    r->fault = false;
    hw_init(&r->arbiter, now);
    (void)hw_configure(&r->arbiter, s->switch_reverse, s->motor_reverse);
    return r->commissioned;
}
bool hrc_reference(hr_controller *r, uint8_t percent, uint8_t raw) {
    return r->commissioned && !r->fault && r->arbiter.armed &&
           idle_released(r, raw) && hp_reference(&r->position, percent);
}
bool hrc_forget_reference(hr_controller *r, uint8_t raw) {
    if (!r->commissioned || r->fault || !r->arbiter.armed || !idle_released(r, raw))
        return false;
    r->position.known = false;
    r->position.started_known = false;
    return true;
}
static void finish(hr_controller *r, uint32_t now, bool invalidate) {
    hp_end(&r->position, now);
    hr_cancel(&r->deadline);
    r->target_active = false;
    if (invalidate) {
        r->position.known = false;
        r->position.started_known = false;
    }
}
void hrc_step(hr_controller *r, uint32_t now, uint8_t raw, hw_cmd command, bool stable) {
    hw_arbiter *a = &r->arbiter;
    if (!r->commissioned || r->fault) {
#ifdef HAVEN_B3Z_AUTO_REFERENCE
        r->reference_queued = r->reference_followup = false;
#endif
        hw_step_guarded(a, now, 255, HW_STOP, false);
        return;
    }
    hp_update(&r->position, now);
    hr_status due = hr_check(&r->deadline, now);
    bool limit = due == HR_LIMIT_DUE;
#ifdef HAVEN_B3Z_AUTO_REFERENCE
    /* Capture only the first accepted request; subsequent motion requests
       do not replace it while the reference transaction is in progress. */
    a->reference_up_only = !r->position.known;
    bool new_press = raw <= 3 && (raw ^ 3u) && (raw ^ 3u) != a->previous;
    bool capture = a->reference_up_only && a->armed && stable && !a->conflict &&
        a->moving == HW_IDLE && a->pending == HW_IDLE &&
        ((raw == 3 && (command == HW_UP || command == HW_DOWN)) ||
         (command == HW_IDLE && new_press && raw != 0));
    uint8_t requested = command == HW_DOWN ||
        (command == HW_IDLE && ((raw == 2) != a->switch_reverse)) ? 0 : 100;
    if (command == HW_STOP || raw > 3 || raw == 0 || a->conflict ||
        (stable && new_press && (a->moving != HW_IDLE || a->pending != HW_IDLE)))
        r->reference_queued = false;
    bool reference_due = a->reference_up_only && a->moving == HW_UP &&
        due == HR_TARGET_DUE && stable && raw <= 3 && raw != 0 &&
        !new_press && !a->conflict && command != HW_STOP && r->deadline.active &&
        r->deadline.planned_ms == r->settings.up_ms;
    if (a->reference_up_only && command == HW_DOWN) command = HW_UP;
#endif
    if (limit || due == HR_TARGET_DUE) command = HW_STOP;
    else if (r->target_active && command != HW_STOP &&
             (a->moving != HW_IDLE || a->pending != HW_IDLE)) command = HW_IDLE;
    hw_cmd before = a->moving;
    /* Unstable samples cannot start movement; dual-low and invalid data
       still stop. Preserve the last accepted snapshot during other transitions. */
    bool invalid = raw > 3;
    bool uncertain_stop = command == HW_STOP && (!stable || raw == 0 || a->conflict);
    /* An unconfirmed dual input stops and disarms; it must not create
       a release-to-run request. A confirmed conflict retains normal policy. */
    uint8_t sample = invalid || uncertain_stop || (raw == 0 && !stable) ? 255 :
        (raw == 0 || stable ? raw : (a->armed ? a->previous ^ 3u : 255u));
    bool allow_start = stable && raw <= 3;
#ifdef HAVEN_B3Z_AUTO_REFERENCE
    if (r->reference_followup && raw != 3) allow_start = false;
#endif
    hw_step_host_limit(a, now, sample, command, allow_start,
                       r->settings.hard_limit_ms);
#ifdef HAVEN_B3Z_AUTO_REFERENCE
    if (capture && (a->moving == HW_UP || a->pending == HW_UP)) {
        r->reference_queued = true;
        r->reference_target = requested;
    }
#endif
    if (before != HW_IDLE && a->moving == HW_IDLE) {
        finish(r, now, limit || invalid);
#ifdef HAVEN_B3Z_AUTO_REFERENCE
        /* An elapsed full opening interval is an estimate, never sensor
           feedback. No reference on STOP, conflict, unstable input or fault. */
        if (reference_due && !r->fault && hp_reference(&r->position, 100) &&
            r->reference_queued && r->reference_target < 100) {
            /* Queue only: the output boundary must first turn the opening
               output off. The common arbiter enforces the full dead time. */
            r->target = r->reference_target;
            r->target_active = true;
            r->reference_followup = true;
            a->pending = HW_DOWN;
        }
        r->reference_queued = false;
#endif
    }
    if (limit) {
        r->fault = true;
        hw_step_guarded(a, now, 255, HW_STOP, false);
    }
    if (before == HW_IDLE && a->moving != HW_IDLE) {
        uint32_t duration = a->moving == HW_UP ? r->settings.up_ms : r->settings.down_ms;
        if (r->position.known) {
            hw_cmd direction;
            uint8_t goal = r->target_active ? r->target : (a->moving == HW_UP ? 100 : 0);
            if (!hp_plan(&r->position, goal, &direction, &duration) || direction != a->moving)
                duration = 0;
        }
        if (!hr_begin(&r->deadline, &r->settings, now, duration)) {
            hw_step_guarded(a, now, sample, HW_STOP, false);
            r->target_active = false;
        } else {
            hp_begin(&r->position, a->moving, now);
        }
    }
    if (a->moving == HW_IDLE && a->pending == HW_IDLE) {
        r->target_active = false;
#ifdef HAVEN_B3Z_AUTO_REFERENCE
        r->reference_queued = r->reference_followup = false;
#endif
    }
#ifdef HAVEN_B3Z_AUTO_REFERENCE
    if (a->moving != HW_IDLE) r->reference_followup = false;
#endif
}
bool hrc_target(hr_controller *r, uint32_t now, uint8_t raw, uint8_t target) {
    if (!r->commissioned || r->fault || !r->arbiter.armed ||
        !idle_released(r, raw)) return false;
#ifdef HAVEN_B3Z_AUTO_REFERENCE
    if (!r->position.known) {
        if (target > 100) return false;
        hrc_step(r, now, raw, HW_UP, true);
        if (r->arbiter.moving != HW_UP && r->arbiter.pending != HW_UP) return false;
        r->reference_queued = true;
        r->reference_target = target;
        return true;
    }
#endif
    hw_cmd direction;
    uint32_t duration;
    if (!hp_plan(&r->position, target, &direction, &duration)) return false;
    if (direction == HW_IDLE) return true;
    /* Submit the target through the existing common arbiter. The duration
       is established at the actual symbolic start, not at queue time. */
    r->target_active = true;
    r->target = target;
    hrc_step(r, now, raw, direction, true);
    return r->arbiter.moving != HW_IDLE || r->arbiter.pending != HW_IDLE;
}
uint8_t hrc_output(const hr_controller *r) {
    return r->commissioned && !r->fault ? hw_output_mask(&r->arbiter) : 0;
}
