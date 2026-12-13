#include "haven_real_output.h"

/* Retain the v139 tested software delay; contact timing is independent. */
#ifdef HAVEN_B3Z_FULL_TRAVEL_TEST
#define HRO_DEAD_MS 1000u
#else
#define HRO_DEAD_MS 500u
#endif

void hro_init(hr_output *o, hr_output_io io) {
    *o = (hr_output){.io=io};
    o->io.clear_both(o->io.context);
    o->off_since = o->io.millis(o->io.context);
}
static void off(hr_output *o, hr_controller *r) {
    if (!o->applied) return;
    o->io.clear_both(o->io.context);
    o->applied = 0;
    o->off_since = o->io.millis(o->io.context);
    r->arbiter.off_since = o->off_since;
    o->last_run_ms = o->off_since - o->on_since;
    /* The estimator may already have ended at the logical STOP. Re-evaluate
       using the recorded direction and actual commanded OFF time. Never
       re-establish an invalidated reference. */
    if (r->position.known && r->position.started_known) {
        r->position.moving = o->direction;
        hp_end(&r->position, o->off_since);
    }
    o->last_direction = o->direction;
    o->direction = HW_IDLE;
}
static bool trip(hr_output *o, hr_controller *r) {
    off(o,r);
    o->fault = true;
    r->fault = true;
    uint32_t now = o->io.millis(o->io.context);
    hw_step_guarded(&r->arbiter, now, 255, HW_STOP, false);
    hp_end(&r->position, now);
    r->position.known = false;
    r->position.started_known = false;
    hr_cancel(&r->deadline);
    r->target_active = false;
#ifdef HAVEN_B3Z_AUTO_REFERENCE
    r->reference_queued = r->reference_followup = false;
#endif
    return false;
}
static bool guard_expired(const hr_output *o, uint32_t now) {
    return (uint32_t)(now - o->guard_since) >= o->guard_limit_ms;
}
static bool stop_checked(hr_output *o, hr_controller *r) {
    bool was_applied = o->applied != 0;
    off(o,r);
    if (was_applied && guard_expired(o,o->off_since)) return trip(o,r);
    return true;
}
bool hro_apply(hr_output *o, hr_controller *r) {
    uint8_t next = hrc_output(r);
    uint32_t now = o->io.millis(o->io.context);
    if (o->fault || next > 2 || (o->applied && next && o->applied != next))
        return trip(o,r);
    /* Independent, immutable upper bound begins before the ON callback.
       Include callback time in the protection bound, not in the estimate. */
    if (o->applied && guard_expired(o,now)) return trip(o,r);
    if (o->applied && (!r->commissioned || r->fault || !r->deadline.active)) {
        /* Normal planned STOP may have already cleared the logical deadline. */
        if (!next && !r->fault && r->commissioned &&
            r->arbiter.moving == HW_IDLE) {
            return stop_checked(o,r);
        }
        return trip(o,r);
    }
    if (o->applied && hr_check(&r->deadline,now) == HR_TARGET_DUE) {
        /* Even if the caller skipped its controller poll, stop the output
           instead of waiting for the hard limit. Disarm until release. */
        hw_step_guarded(&r->arbiter, now, 255, HW_STOP, false);
        if (!stop_checked(o,r)) return false;
        hp_end(&r->position,o->off_since);
        hr_cancel(&r->deadline);
        r->target_active = false;
#ifdef HAVEN_B3Z_AUTO_REFERENCE
        r->reference_queued = r->reference_followup = false;
#endif
        return true;
    }
    if (next == o->applied) return true;
    if (!next) return stop_checked(o,r);
    if (!r->deadline.active || r->position.moving != r->arbiter.moving ||
        hr_check(&r->deadline,now) != HR_RUNNING ||
        (uint32_t)(now - o->off_since) < HRO_DEAD_MS)
        return trip(o,r);
    /* Clear both before every start; re-check the elapsed time since
       the last actual commanded OFF, not just the arbiter transition. */
    o->io.clear_both(o->io.context);
    now = o->io.millis(o->io.context);
    if (hr_check(&r->deadline,now) != HR_RUNNING) return trip(o,r);
    o->guard_since = now;
    o->guard_limit_ms = r->deadline.hard_limit_ms;
#ifdef HAVEN_B3Z_REAL_GPIO_BENCH
    /* Preserve the legacy physical pulse ceiling in this profile. */
    if (o->guard_limit_ms > 2000u) o->guard_limit_ms = 2000u;
#endif
    o->io.set_one(o->io.context,next);
    o->applied = next;
    o->direction = r->arbiter.moving;
    o->on_since = o->io.millis(o->io.context);
    /* Anchor the deadline and estimator to the commanded output write. */
    r->arbiter.started = o->on_since;
    r->deadline.started = o->on_since;
    r->position.started = o->on_since;
    if (guard_expired(o,o->on_since)) return trip(o,r);
    return true;
}
