#include "haven_wall_arbiter.h"

#if defined(HAVEN_B3Z_TIMING_BENCH) && !defined(HAVEN_B3Z_FULL_TRAVEL_TEST)
#define DEAD_MS 500u
#else
#define DEAD_MS 1000u
#endif
#define RUN_MS 2000u

void hw_init(hw_arbiter *a, uint32_t now) {
    *a = (hw_arbiter){.off_since = now};
}
static void stop(hw_arbiter *a, uint32_t now) {
    if (a->moving != HW_IDLE) a->off_since = now;
    a->moving = HW_IDLE;
    a->pending = HW_IDLE;
    a->conditional = false;
}
static hw_cmd direction(const hw_arbiter *a, uint8_t pressed) {
#ifdef HAVEN_B3Z_AUTO_REFERENCE
    if (a->reference_up_only) return HW_UP;
#endif
    /* Actual v133 mapping: PB5 low = UP, PC2 low = DOWN. */
    return ((pressed == 2u) != a->switch_reverse) ? HW_UP : HW_DOWN;
}
static void request(hw_arbiter *a, hw_cmd cmd, bool conditional) {
    a->pending = cmd;
    a->conditional = conditional;
}
bool hw_configure(hw_arbiter *a, bool switch_reverse, bool motor_reverse) {
    if (a->moving != HW_IDLE) return false;
    a->pending = HW_IDLE;
    a->conditional = false;
    a->armed = false;
    a->conflict = false;
    a->switch_reverse = switch_reverse;
    a->motor_reverse = motor_reverse;
    return true;
}
static void hw_step_with_limit(hw_arbiter *a, uint32_t now, uint8_t raw_levels, hw_cmd remote, bool allow_start, uint32_t run_limit) {
    if (raw_levels > 3u) {
        stop(a, now);
        a->armed = false;
        a->conflict = false;
        return;
    }
    const uint8_t pressed = raw_levels ^ 3u;
    const uint8_t previous = a->previous;
    a->previous = pressed;
    if (!a->armed) {
        stop(a, now);
        if (!pressed) a->armed = true;
        return;
    }
    if (pressed == 3u) {
        stop(a, now);
        a->conflict = true;
        return;
    }
    if (remote == HW_STOP) {
        stop(a, now);
        a->conflict = false;
        return;
    }
    /* A timeout takes precedence over requests in the same step. */
    if (a->moving != HW_IDLE && (uint32_t)(now - a->started) >= run_limit) {
        stop(a, now);
        a->conflict = false;
        return;
    }
    if (a->conflict) {
        a->conflict = false;
        if (pressed) request(a, direction(a, pressed), true);
        else stop(a, now);
        /* Do not replay a remote command on conflict release. */
    } else if (pressed && pressed != previous) {
        if (a->moving != HW_IDLE || a->pending != HW_IDLE) {
            stop(a, now);
            return;
        }
        request(a, direction(a, pressed), false);
    } else if (a->conditional && !pressed) {
        stop(a, now);
        return;
    } else if (remote == HW_UP || remote == HW_DOWN) {
        if (a->conditional) {
            /* Conditional local request may not be replaced by remote movement. */
        } else if (a->moving == remote) {
            /* Repeated remote commands do not extend the pulse. */
        } else {
            if (a->moving != HW_IDLE) stop(a, now);
            request(a, remote, false);
        }
    }
    if (allow_start && a->moving == HW_IDLE && a->pending != HW_IDLE &&
        (uint32_t)(now - a->off_since) >= DEAD_MS) {
        a->moving = a->pending;
        a->pending = HW_IDLE;
        a->conditional = false;
        a->started = now;
    }
}
void hw_step_guarded(hw_arbiter *a, uint32_t now, uint8_t raw_levels, hw_cmd remote, bool allow_start) {
    hw_step_with_limit(a, now, raw_levels, remote, allow_start, RUN_MS);
}
#if defined(HAVEN_HOST_REAL_TRAVEL) || defined(HAVEN_B3Z_REAL_SHADOW)
#if defined(HAVEN_HOST_REAL_TRAVEL) && (defined(HAVEN_B3Z_WALL_BENCH) || defined(HAVEN_B3Z_DIAG))
#error Host real-travel simulation cannot be combined with target bench profiles
#endif
void hw_step_host_limit(hw_arbiter *a, uint32_t now, uint8_t raw_levels, hw_cmd remote, bool allow_start, uint32_t run_limit) {
    hw_step_with_limit(a, now, raw_levels, remote, allow_start, run_limit);
}
#endif
void hw_step(hw_arbiter *a, uint32_t now, uint8_t raw_levels, hw_cmd remote) {
    hw_step_guarded(a, now, raw_levels, remote, true);
}
uint8_t hw_output_mask(const hw_arbiter *a) {
    if (!a->armed || a->conflict || a->moving == HW_IDLE) return 0u;
    return ((a->moving == HW_UP) != a->motor_reverse) ? 1u : 2u;
}
