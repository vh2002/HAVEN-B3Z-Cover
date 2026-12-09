#include <assert.h>
#include <stdint.h>
#include "haven_wall_arbiter.h"

static hw_arbiter a;
static void check(uint32_t t, uint8_t raw, hw_cmd remote, uint8_t output) {
    hw_step(&a, t, raw, remote);
    assert(hw_output_mask(&a) == output);
    assert(hw_output_mask(&a) != 3);
}
static void ready(void) {
    hw_init(&a, 0);
    check(0, 3, HW_IDLE, 0);
    check(1000, 3, HW_IDLE, 0);
}
int main(void) {
    /* W01-W06: momentary local start, release, either press stops. */
    for (unsigned first = 1; first <= 2; ++first) {
        for (unsigned second = 1; second <= 2; ++second) {
            ready();
            check(1000, first, HW_IDLE, first);
            check(1100, 3, HW_IDLE, first);
            check(1200, second, HW_IDLE, 0);
            check(1300, 3, HW_IDLE, 0);
            check(2300, 3, HW_IDLE, 0);
        }
    }
    /* W07-W12: conflict in idle / either direction, conditional release. */
    for (unsigned first = 0; first <= 2; ++first) {
        for (unsigned remain = 1; remain <= 2; ++remain) {
            ready();
            if (first) {
                check(1000, first, HW_IDLE, first);
                check(1050, 3, HW_IDLE, first);
            }
            check(1100, 0, HW_UP, 0);
            check(1200, 0, HW_DOWN, 0);
            check(1250, remain, HW_IDLE, first ? 0 : remain);
            if (first) {
                check(2099, remain, HW_IDLE, 0);
                check(2100, remain, HW_IDLE, remain);
            }
        }
    }
    ready();
    check(1000, 1, HW_IDLE, 1);
    check(1100, 0, HW_IDLE, 0);
    check(1200, 2, HW_IDLE, 0);
    check(1300, 3, HW_IDLE, 0);
    check(3000, 3, HW_IDLE, 0);
    ready();
    check(1000, 1, HW_IDLE, 1);
    check(1100, 0, HW_IDLE, 0);
    check(1200, 2, HW_IDLE, 0);
    check(1300, 0, HW_IDLE, 0);
    check(1400, 3, HW_IDLE, 0);
    check(3000, 3, HW_IDLE, 0);
    /* W13-W15: rapid distinct press, cancellation, blocked remote. */
    ready();
    check(1000, 1, HW_IDLE, 1);
    check(1050, 3, HW_IDLE, 1);
    check(1100, 2, HW_IDLE, 0);
    check(1150, 3, HW_IDLE, 0);
    check(1200, 2, HW_IDLE, 0);
    check(1250, 3, HW_IDLE, 0);
    check(2099, 3, HW_IDLE, 0);
    check(2100, 3, HW_IDLE, 2);
    for (unsigned remote_stop = 0; remote_stop <= 1; ++remote_stop) {
        ready();
        check(1000, 1, HW_IDLE, 1);
        check(1100, 3, HW_STOP, 0);
        check(1200, 2, HW_IDLE, 0);
        check(1300, 3, HW_IDLE, 0);
        check(1400, remote_stop ? 3 : 1, remote_stop ? HW_STOP : HW_IDLE, 0);
        check(3000, 3, HW_IDLE, 0);
    }
    ready();
    check(1000, 0, HW_UP, 0);
    check(3000, 0, HW_DOWN, 0);
    check(4000, 3, HW_UP, 0);
    check(5000, 3, HW_IDLE, 0);
    /* W17: startup held / invalid snapshot; no stale remote replay. */
    for (unsigned raw = 0; raw <= 2; ++raw) {
        hw_init(&a, 0);
        check(0, raw, HW_UP, 0);
        check(1000, raw, HW_DOWN, 0);
        check(1100, 3, HW_IDLE, 0);
        check(1200, 1, HW_IDLE, 1);
        check(1300, 255, HW_UP, 0);
        check(3000, 1, HW_UP, 0);
    }
    /* W18-W19: reversal independence; no config while running. */
    for (unsigned s = 0; s <= 1; ++s) {
        for (unsigned m = 0; m <= 1; ++m) {
            ready();
            assert(hw_configure(&a, s, m));
            check(1000, 1, HW_IDLE, 0);
            check(1100, 3, HW_IDLE, 0);
            check(1200, 1, HW_IDLE, (s ^ m) ? 2 : 1);
            assert(!hw_configure(&a, !s, !m));
            check(1300, 3, HW_STOP, 0);
            check(1400, 1, HW_IDLE, 0);
            assert(hw_configure(&a, s, m));
            check(2500, 1, HW_IDLE, 0);
            check(2600, 3, HW_IDLE, 0);
            check(2700, 2, HW_IDLE, (s ^ m) ? 1 : 2);
        }
    }
    /* W21-W22: fixed timeout and stop priority; unsigned timer wrap. */
    ready();
    check(1000, 1, HW_IDLE, 1);
    check(2000, 3, HW_UP, 1);
    check(2999, 3, HW_UP, 1);
    check(3000, 3, HW_DOWN, 0);
    check(3001, 1, HW_STOP, 0);
    check(4000, 3, HW_IDLE, 0);
    hw_init(&a, UINT32_MAX - 500u);
    check(UINT32_MAX - 500u, 3, HW_IDLE, 0);
    check(UINT32_MAX - 400u, 1, HW_IDLE, 0);
    check(498u, 3, HW_IDLE, 0);
    check(499u, 3, HW_IDLE, 1);
    check(2499u, 3, HW_IDLE, 0);
    return 0;
}
