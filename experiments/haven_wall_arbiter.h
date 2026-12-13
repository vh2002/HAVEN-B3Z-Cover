#ifndef HAVEN_WALL_ARBITER_H
#define HAVEN_WALL_ARBITER_H
#include <stdbool.h>
#include <stdint.h>

/* Logical commands, never GPIO values. Bench state machine. */
typedef enum { HW_IDLE, HW_UP, HW_DOWN, HW_STOP } hw_cmd;
typedef struct {
    hw_cmd moving, pending;
    uint32_t off_since, started;
    uint8_t previous;
    bool armed, conflict, conditional, switch_reverse, motor_reverse;
#ifdef HAVEN_B3Z_AUTO_REFERENCE
    bool reference_up_only;
#endif
} hw_arbiter;
void hw_init(hw_arbiter *a, uint32_t now);
/* One stable atomic input snapshot: bit 0 PC2, bit 1 PB5, 1=HIGH.
 * Feed HW_STOP for remote stop, HW_IDLE for no remote command.
 * Call with monotonic modulo-32-bit time, even without input changes.
 * This core has no GPIO, Zigbee, NVM or scheduler integration. */
/* allow_start=false still processes STOP and timeout, but prevents energizing. */
void hw_step_guarded(hw_arbiter *a, uint32_t now, uint8_t raw_levels, hw_cmd remote, bool allow_start);
void hw_step(hw_arbiter *a, uint32_t now, uint8_t raw_levels, hw_cmd remote);
bool hw_configure(hw_arbiter *a, bool switch_reverse, bool motor_reverse);
#if defined(HAVEN_HOST_REAL_TRAVEL) || defined(HAVEN_B3Z_REAL_SHADOW)
/* Symbolic simulation only; original bench API keeps its fixed cap. */
void hw_step_host_limit(hw_arbiter *a, uint32_t now, uint8_t raw_levels, hw_cmd remote, bool allow_start, uint32_t run_limit);
#endif
uint8_t hw_output_mask(const hw_arbiter *a);
#endif
