#ifndef HAVEN_DIAG_H
#define HAVEN_DIAG_H
#include <stdint.h>
#ifdef HAVEN_B3Z_WALL_BENCH
#include <stdbool.h>
#endif
#define HAVEN_DIAG_FIELD_COUNT    19
extern uint32_t haven_diag_flash_size;
extern uint8_t  haven_diag_status;
extern uint8_t  haven_diag_values[1 + 2 * HAVEN_DIAG_FIELD_COUNT];
void haven_diag_collect(void);

#ifdef HAVEN_B3Z_INPUT_PROBE
extern uint8_t  haven_input_levels;
extern uint32_t haven_input_s1_edges;
extern uint32_t haven_input_s2_edges;
void haven_input_init(void);
void haven_input_poll(void);

#endif

#ifdef HAVEN_B3Z_WALL_BENCH
uint8_t haven_input_raw_levels(void);
bool haven_input_confirmed(uint8_t raw);
void haven_wall_init(void);
void haven_wall_poll(void);

#if defined(HAVEN_B3Z_CALIBRATION_BENCH) || defined(HAVEN_B3Z_REAL_SHADOW)
void haven_wall_calibration_attr_written(uint8_t endpoint, uint16_t attr);

#endif

#endif

#endif
