#ifndef HAVEN_REAL_OUTPUT_H
#define HAVEN_REAL_OUTPUT_H
#include "haven_real_controller.h"

/* Hardware-independent output boundary. Callbacks are mock outputs in
 * current builds. Timestamps refer to commanded writes, not contact feedback. */
typedef struct {
    void *context;
    void (*clear_both)(void *context);
    void (*set_one)(void *context, uint8_t mask);
    uint32_t (*millis)(void *context);
} hr_output_io;
typedef struct {
    hr_output_io io;
    uint8_t applied;
    hw_cmd direction, last_direction;
    uint32_t off_since, on_since, last_run_ms;
    uint32_t guard_since, guard_limit_ms;
    bool fault;
} hr_output;
void hro_init(hr_output *o, hr_output_io io);
bool hro_apply(hr_output *o, hr_controller *r);
#endif
