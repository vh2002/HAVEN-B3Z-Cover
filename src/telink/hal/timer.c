#include "hal/timer.h"
#pragma pack(push, 1)
#include "tl_common.h"
#pragma pack(pop)
#include <stdint.h>

uint32_t hal_millis() {
#ifdef HAVEN_B3Z_FULL_GPIO_CANDIDATE
    /* Subtract raw 32-bit ticks before converting units. The main loop
     * samples regularly, well within one hardware timer wrap (268 s).
     * Retain fractional ticks so frequent calls do not lose time.
     * Serialize the accumulator against interrupt-context callers. */
    static uint32_t previous_ticks;
    static uint32_t milliseconds;
    static uint32_t remainder;

    unsigned char irq   = irq_disable();
    uint32_t      now   = clock_time();
    uint32_t      delta = now - previous_ticks;
    previous_ticks = now;
    milliseconds  += delta / CLOCK_16M_SYS_TIMER_CLK_1MS;
    remainder     += delta % CLOCK_16M_SYS_TIMER_CLK_1MS;
    if (remainder >= CLOCK_16M_SYS_TIMER_CLK_1MS) {
        remainder -= CLOCK_16M_SYS_TIMER_CLK_1MS;
        milliseconds++;
    }
    uint32_t result = milliseconds;
    irq_restore(irq);
    return result;
#else
    // Convert system ticks directly to milliseconds
    // clock_time() returns ticks at 16MHz, so divide by 16000 for milliseconds
    return clock_time() / CLOCK_16M_SYS_TIMER_CLK_1MS;
#endif
}
